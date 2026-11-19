#include "greetd/conversation.h"

#include <poll.h>
#include <string.h>

#include "input/secret.h"
#include "log.h"
#include "sessions/exec.h"
#include "utf8.h"

static const char *const session_env[] = {"XDG_SESSION_TYPE=wayland"};

static bool online(const struct conversation *c) {
	return c->socket.fd >= 0;
}

// greetd's texts are untrusted, so they are logged as one cleaned line
static void log_text(enum log_level level, const char *what,
	const struct greetd_reply *reply) {
	char line[GREETD_TEXT_MAX];
	size_t length =
		utf8_line(reply->text, reply->length, line, sizeof line);
	log_at(level, "%s \"%.*s\"", what, (int)length, line);
}

static void lost(struct conversation *c, const char *why) {
	log_error("lost the connection to greetd: %s", why);
	greetd_socket_close(&c->socket);
	c->state = CONVERSATION_IDLE;
}

// the request is already in the socket's frame
static void send_request(struct conversation *c, enum conversation_state next) {
	c->state = next;
	if (!greetd_socket_send(&c->socket)) {
		lost(c, "failed to send a request");
	}
}

static void create(struct conversation *c) {
	if (!online(c) || c->user_length == 0) {
		return;
	}
	greetd_request_create(c->socket.out, c->user, c->user_length);
	log_info("creating a session");
	send_request(c, CONVERSATION_CREATING);
}

// again: start over at the first prompt once greetd has cancelled, a failed
// create never does, so an error cannot loop
static void cancel(struct conversation *c, bool again) {
	c->escaped = false;
	c->again = again;
	greetd_request_cancel(c->socket.out);
	send_request(c, CONVERSATION_CANCELLING);
}

static void start(struct conversation *c) {
	struct command command;
	if (!exec_split(c->command, strlen(c->command), &command) ||
		command.count == 0) {
		log_error("session.command is empty; no session to start");
		cancel(c, false);
		return;
	}
	if (!greetd_request_start(c->socket.out, command.argv, command.count,
		    session_env, 1)) {
		log_error("session.command is too long to send to greetd");
		cancel(c, false);
		return;
	}
	log_info("authenticated; starting the session");
	send_request(c, CONVERSATION_STARTING);
}

// a reply to create_session or to an answer
static void progress(struct conversation *c, const struct greetd_reply *reply,
	bool answered) {
	if (c->escaped) {
		cancel(c, true);
		return;
	}
	switch (reply->type) {
	case GREETD_PROMPT_VISIBLE:
	case GREETD_PROMPT_SECRET:
		log_text(LOG_INFO,
			reply->type == GREETD_PROMPT_SECRET
				? "greetd asks (hidden)"
				: "greetd asks (visible)",
			reply);
		c->prompt = reply->type;
		c->state = CONVERSATION_PROMPTING;
		break;
	// greetd wants these answered with no response
	case GREETD_NOTE_INFO:
	case GREETD_NOTE_ERROR:
		log_text(reply->type == GREETD_NOTE_INFO ? LOG_INFO : LOG_WARN,
			"greetd says", reply);
		greetd_request_answer(c->socket.out, NULL, 0);
		send_request(c, CONVERSATION_ANSWERING);
		break;
	case GREETD_SUCCESS:
		start(c);
		break;
	case GREETD_ERROR:
	case GREETD_AUTH_ERROR:
		log_text(LOG_WARN, "greetd refused the login:", reply);
		c->failed = reply->type == GREETD_AUTH_ERROR;
		cancel(c, answered);
		break;
	}
}

static void cancelled(
	struct conversation *c, const struct greetd_reply *reply) {
	c->state = CONVERSATION_IDLE;
	if (reply->type != GREETD_SUCCESS) {
		log_text(LOG_WARN,
			"greetd could not cancel the session:", reply);
		return;
	}
	log_info("cancelled the session");
	if (c->again) {
		create(c);
	}
}

static void handle(struct conversation *c, const struct greetd_reply *reply) {
	switch (c->state) {
	case CONVERSATION_CREATING:
	case CONVERSATION_ANSWERING:
		progress(c, reply, c->state == CONVERSATION_ANSWERING);
		break;
	case CONVERSATION_STARTING:
		if (reply->type == GREETD_SUCCESS) {
			log_info("greetd scheduled the session; exiting");
			c->state = CONVERSATION_STARTED;
		} else {
			log_text(LOG_ERROR,
				"greetd could not start the session:", reply);
			cancel(c, false);
		}
		break;
	case CONVERSATION_CANCELLING:
		cancelled(c, reply);
		break;
	case CONVERSATION_IDLE:
	case CONVERSATION_PROMPTING:
	case CONVERSATION_STARTED:
		log_warn("greetd sent a reply to no request; cancelling");
		cancel(c, false);
		break;
	}
}

void conversation_init(struct conversation *conversation, const char *user,
	const char *command) {
	*conversation = (struct conversation){
		.socket = {.fd = -1},
		.command = command,
	};
	size_t length = strnlen(user, sizeof conversation->user - 1);
	memcpy(conversation->user, user, length);
	conversation->user_length = length;
}

void conversation_connect(struct conversation *conversation, const char *path) {
	if (!path || !path[0]) {
		log_error("GREETD_SOCK is not set; nobody can log in");
		return;
	}
	if (greetd_socket_open(&conversation->socket, path)) {
		log_info("connected to greetd");
		create(conversation);
	}
}

void conversation_finish(struct conversation *conversation) {
	greetd_socket_close(&conversation->socket);
}

short conversation_events(const struct conversation *conversation) {
	if (!online(conversation)) {
		return 0;
	}
	return (short)(POLLIN |
		       (greetd_socket_pending(&conversation->socket) ? POLLOUT
								     : 0));
}

static void read_replies(struct conversation *c) {
	while (online(c) && c->state != CONVERSATION_STARTED) {
		const char *payload = NULL;
		size_t length = 0;
		switch (greetd_socket_read(&c->socket, &payload, &length)) {
		case GREETD_READ_AGAIN:
			return;
		case GREETD_READ_LOST:
			lost(c, "greetd closed it");
			return;
		case GREETD_READ_BAD:
			lost(c, "a reply longer than any greetd sends");
			return;
		case GREETD_READ_DONE:
			break;
		}
		// a reply we cannot read counts as an error for the request
		struct greetd_reply reply;
		if (!greetd_reply_parse(payload, length, &reply)) {
			log_warn("greetd sent a reply greetd-ipc(7) does not "
				 "describe");
			reply = (struct greetd_reply){.type = GREETD_ERROR};
		}
		handle(c, &reply);
	}
}

void conversation_ready(struct conversation *conversation, short revents) {
	if (!online(conversation)) {
		return;
	}
	if ((revents & POLLOUT) && !greetd_socket_send(&conversation->socket)) {
		lost(conversation, "failed to send a request");
		return;
	}
	if (revents & (POLLIN | POLLHUP | POLLERR)) {
		read_replies(conversation);
	}
}

static bool take_user(struct conversation *c, const struct secret *text) {
	if (text->length == 0) {
		return false;
	}
	if (text->length >= sizeof c->user) {
		log_warn("the login name is longer than %zu bytes",
			sizeof c->user - 1);
		return false;
	}
	memcpy(c->user, text->bytes, text->length);
	c->user[text->length] = '\0';
	c->user_length = text->length;
	c->user_typed = true;
	create(c);
	return true;
}

bool conversation_submit(
	struct conversation *conversation, const struct secret *text) {
	struct conversation *c = conversation;
	if (!online(c)) {
		log_warn("not connected to greetd; cannot log in");
		return false;
	}
	if (c->state == CONVERSATION_IDLE) {
		if (c->user_length > 0) {
			// after a failed create, Enter tries again
			create(c);
			return false;
		}
		return take_user(c, text);
	}
	// an empty Enter while a failure shows would only feed pam_faillock
	if (c->state != CONVERSATION_PROMPTING ||
		(text->length == 0 && c->failed)) {
		return false;
	}
	greetd_request_answer(c->socket.out, text->bytes, text->length);
	c->failed = false;
	send_request(c, CONVERSATION_ANSWERING);
	return true;
}

static void forget_typed_user(struct conversation *c) {
	if (c->user_typed) {
		explicit_bzero(c->user, sizeof c->user);
		c->user_length = 0;
		c->user_typed = false;
	}
}

bool conversation_escape(struct conversation *conversation) {
	struct conversation *c = conversation;
	switch (c->state) {
	case CONVERSATION_IDLE:
		if (!c->user_typed) {
			return false;
		}
		forget_typed_user(c);
		return true;
	case CONVERSATION_PROMPTING:
		forget_typed_user(c);
		cancel(c, true);
		return true;
	// one request at a time: the cancel waits for the reply
	case CONVERSATION_CREATING:
	case CONVERSATION_ANSWERING:
		forget_typed_user(c);
		c->escaped = true;
		return true;
	case CONVERSATION_CANCELLING:
		forget_typed_user(c);
		c->again = true;
		return true;
	case CONVERSATION_STARTING:
	case CONVERSATION_STARTED:
		break;
	}
	return false;
}

bool conversation_checking(const struct conversation *conversation) {
	enum conversation_state state = conversation->state;
	return state == CONVERSATION_ANSWERING ||
	       state == CONVERSATION_STARTING || state == CONVERSATION_STARTED;
}
