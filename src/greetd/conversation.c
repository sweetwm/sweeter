#include "greetd/conversation.h"

#include <poll.h>
#include <stdio.h>
#include <string.h>

#include "greetd/refusal.h"
#include "input/secret.h"
#include "log.h"
#include "sessions/exec.h"
#include "sessions/sessions.h"
#include "utf8.h"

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

static size_t clean(const struct greetd_reply *reply, char *out) {
	size_t length = utf8_line(
		reply->text, reply->length, out, CONVERSATION_TEXT_SIZE - 1);
	out[length] = '\0';
	return length;
}

static void forget_note(struct conversation *c) {
	c->note[0] = '\0';
	c->note_error = false;
}

// PAM may explain in parts (a lockout, then the time left), so the texts of
// one conversation join, newest last
static void note(
	struct conversation *c, const char *text, size_t size, bool error) {
	size_t used = strlen(c->note);
	size_t at = used > 0 ? used + 1 : 0;
	if (at + 1 >= sizeof c->note) {
		return;
	}
	size_t length =
		utf8_line(text, size, c->note + at, sizeof c->note - 1 - at);
	if (length == 0) {
		return;
	}
	if (used > 0) {
		c->note[used] = ' ';
	}
	c->note[at + length] = '\0';
	c->note_error |= error;
}

// the field's text was typed for a hidden field, so it goes nowhere else
static void drop_answer(struct conversation *c) {
	if (c->answer) {
		secret_clear(c->answer);
		c->answer = NULL;
	}
}

// a prompt reads as a placeholder, so "Password:" shows as "Password"
static void keep_prompt(
	struct conversation *c, const struct greetd_reply *reply) {
	size_t length = clean(reply, c->prompt_text);
	while (length > 0 && (c->prompt_text[length - 1] == ':' ||
				     c->prompt_text[length - 1] == ' ')) {
		c->prompt_text[--length] = '\0';
	}
}

static void lost(struct conversation *c, const char *why) {
	log_error("lost the connection to greetd: %s", why);
	drop_answer(c);
	greetd_socket_close(&c->socket);
	c->state = CONVERSATION_IDLE;
	c->offline = "Lost the connection to greetd";
}

// the request is already in the socket's frame
static void send_request(struct conversation *c, enum conversation_state next) {
	c->state = next;
	if (!greetd_socket_send(&c->socket)) {
		lost(c, "failed to send a request");
	}
}

static void create(struct conversation *c) {
	greetd_request_create(c->socket.out, c->user, c->user_length);
	log_info("creating a session");
	send_request(c, CONVERSATION_CREATING);
}

// nothing starts over by itself: the next session waits for the next submit
static void cancel(struct conversation *c) {
	c->escaped = false;
	drop_answer(c);
	greetd_request_cancel(c->socket.out);
	send_request(c, CONVERSATION_CANCELLING);
}

static void no_session(struct conversation *c, const char *why) {
	log_error("%s", why);
	forget_note(c);
	note(c, "No session to start", strlen("No session to start"), true);
	cancel(c);
}

// session.command has no desktop names, so it gets only the type, and the
// console runs on the VT
static void start(struct conversation *c) {
	const struct session *session = sessions_chosen(c->sessions);
	struct command command;
	if (!session || !sessions_command(session, c->user, &command)) {
		no_session(c, "no session to start");
		return;
	}
	char desktop[ENTRY_TEXT_SIZE + 32];
	char current[ENTRY_TEXT_SIZE + 32];
	snprintf(
		desktop, sizeof desktop, "XDG_SESSION_DESKTOP=%s", session->id);
	snprintf(current, sizeof current, "XDG_CURRENT_DESKTOP=%s",
		session->entry.desktops[0] ? session->entry.desktops
					   : session->id);
	const char *env[] = {session->console ? "XDG_SESSION_TYPE=tty"
					      : "XDG_SESSION_TYPE=wayland",
		desktop, current};
	bool named = session->id[0] && !session->console;
	if (!greetd_request_start(c->socket.out, command.argv, command.count,
		    env, named ? 3 : 1)) {
		no_session(c, "the session's command is too long to send to "
			      "greetd");
		return;
	}
	log_info("authenticated; starting %s", session->entry.name);
	send_request(c, CONVERSATION_STARTING);
}

static void answer(struct conversation *c, struct secret *text) {
	greetd_request_answer(c->socket.out, text->bytes, text->length);
	secret_clear(text);
	c->answer = NULL;
	c->answers++;
	send_request(c, CONVERSATION_ANSWERING);
}

static const char *wrong(const struct conversation *c) {
	if (c->note[0] || c->answers == 0) {
		return "Login failed";
	}
	if (c->answers > 1) {
		return "Wrong password or code";
	}
	return c->prompt == GREETD_PROMPT_SECRET ? "Wrong password"
						 : "Wrong code";
}

// the log keeps greetd's own text
static void refused(struct conversation *c, const struct greetd_reply *reply) {
	log_text(LOG_WARN, "greetd refused the login:", reply);
	const char *words =
		greetd_refusal(reply->text, reply->length, wrong(c));
	note(c, words, strlen(words), true);
	c->refused = reply->type == GREETD_AUTH_ERROR;
	cancel(c);
}

// a reply to create_session or to an answer
static void progress(struct conversation *c, const struct greetd_reply *reply) {
	if (c->escaped) {
		cancel(c);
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
		keep_prompt(c, reply);
		// an empty text waits, as a password stack would only count it
		if (reply->type == GREETD_PROMPT_SECRET && c->answer &&
			c->answer->length > 0) {
			answer(c, c->answer);
			break;
		}
		drop_answer(c);
		c->state = CONVERSATION_PROMPTING;
		break;
	// greetd wants these answered with no response
	case GREETD_NOTE_INFO:
	case GREETD_NOTE_ERROR:
		log_text(reply->type == GREETD_NOTE_INFO ? LOG_INFO : LOG_WARN,
			"greetd says", reply);
		note(c, reply->text, reply->length,
			reply->type == GREETD_NOTE_ERROR);
		greetd_request_answer(c->socket.out, NULL, 0);
		send_request(c, CONVERSATION_ANSWERING);
		break;
	case GREETD_SUCCESS:
		drop_answer(c);
		start(c);
		break;
	case GREETD_ERROR:
	case GREETD_AUTH_ERROR:
		refused(c, reply);
		break;
	}
}

// greetd drops the session before it tells the session's worker, so an error
// still means it is gone: after a refusal that worker has already exited
static void cancelled(
	struct conversation *c, const struct greetd_reply *reply) {
	c->state = CONVERSATION_IDLE;
	if (reply->type == GREETD_SUCCESS) {
		log_info("cancelled the session");
	} else {
		log_text(LOG_INFO, "cancelled the session; greetd said", reply);
	}
}

static void handle(struct conversation *c, const struct greetd_reply *reply) {
	switch (c->state) {
	case CONVERSATION_CREATING:
	case CONVERSATION_ANSWERING:
		progress(c, reply);
		break;
	case CONVERSATION_STARTING:
		if (reply->type == GREETD_SUCCESS) {
			log_info("greetd scheduled the session; exiting");
			c->state = CONVERSATION_STARTED;
		} else {
			log_text(LOG_ERROR,
				"greetd could not start the session:", reply);
			static const char failed[] =
				"The session failed to start";
			note(c, failed, strlen(failed), true);
			cancel(c);
		}
		break;
	case CONVERSATION_CANCELLING:
		cancelled(c, reply);
		break;
	case CONVERSATION_IDLE:
	case CONVERSATION_PROMPTING:
	case CONVERSATION_STARTED:
		log_warn("greetd sent a reply to no request; cancelling");
		cancel(c);
		break;
	}
}

void conversation_init(struct conversation *conversation, const char *user,
	const struct sessions *sessions) {
	*conversation = (struct conversation){
		.socket = {.fd = -1},
		.sessions = sessions,
	};
	size_t length = strnlen(user, sizeof conversation->user - 1);
	memcpy(conversation->user, user, length);
	conversation->user_length = length;
}

void conversation_connect(struct conversation *conversation, const char *path) {
	if (!path || !path[0]) {
		log_error("GREETD_SOCK is not set; nobody can log in");
		conversation->offline = "GREETD_SOCK is not set";
		return;
	}
	if (!greetd_socket_open(&conversation->socket, path)) {
		conversation->offline = "Not connected to greetd";
		return;
	}
	log_info("connected to greetd");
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
		if (greetd_socket_pending(&c->socket)) {
			lost(c, "a reply before our request was sent");
			return;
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

// the login step asks greetd nothing: the session waits for the password
static bool take_user(struct conversation *c, struct secret *text) {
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
	forget_note(c);
	secret_clear(text);
	return true;
}

bool conversation_submit(
	struct conversation *conversation, struct secret *text) {
	struct conversation *c = conversation;
	// the loss was logged once and the status line says it
	if (!online(c)) {
		return false;
	}
	if (c->state == CONVERSATION_IDLE) {
		if (c->user_length == 0) {
			return take_user(c, text);
		}
		forget_note(c);
		c->answers = 0;
		c->answer = text;
		create(c);
		return true;
	}
	if (c->state != CONVERSATION_PROMPTING) {
		return false;
	}
	answer(c, text);
	return true;
}

// Escape takes greetd's last text with it, and a typed login
static void forget_typed_user(struct conversation *c) {
	forget_note(c);
	if (c->user_typed) {
		explicit_bzero(c->user, sizeof c->user);
		c->user_length = 0;
		c->user_typed = false;
	}
}

bool conversation_switch(
	struct conversation *conversation, const char *login, size_t length) {
	struct conversation *c = conversation;
	bool same = !c->user_typed && length == c->user_length &&
		    memcmp(login, c->user, length) == 0;
	if (same || length >= sizeof c->user ||
		c->state == CONVERSATION_STARTING ||
		c->state == CONVERSATION_STARTED) {
		return false;
	}
	explicit_bzero(c->user, sizeof c->user);
	memcpy(c->user, login, length);
	c->user_length = length;
	c->user_typed = false;
	forget_note(c);
	// an open conversation followed a submit, so its cancel may count
	switch (c->state) {
	case CONVERSATION_PROMPTING:
		cancel(c);
		break;
	// one request at a time: the cancel waits for the reply
	case CONVERSATION_CREATING:
	case CONVERSATION_ANSWERING:
		c->escaped = true;
		drop_answer(c);
		break;
	case CONVERSATION_IDLE:
	case CONVERSATION_CANCELLING:
	case CONVERSATION_STARTING:
	case CONVERSATION_STARTED:
		break;
	}
	return true;
}

bool conversation_escape(struct conversation *conversation) {
	struct conversation *c = conversation;
	switch (c->state) {
	// nothing open, so nothing to cancel: a cancel at a PAM prompt counts
	// as a failed login
	case CONVERSATION_IDLE:
	case CONVERSATION_CANCELLING:
		if (!c->user_typed && !c->note[0]) {
			return false;
		}
		forget_typed_user(c);
		return true;
	case CONVERSATION_PROMPTING:
		forget_typed_user(c);
		cancel(c);
		return true;
	// one request at a time: the cancel waits for the reply
	case CONVERSATION_CREATING:
	case CONVERSATION_ANSWERING:
		forget_typed_user(c);
		c->escaped = true;
		drop_answer(c);
		return true;
	case CONVERSATION_STARTING:
	case CONVERSATION_STARTED:
		break;
	}
	return false;
}

bool conversation_checking(const struct conversation *conversation) {
	enum conversation_state state = conversation->state;
	return state == CONVERSATION_CREATING ||
	       state == CONVERSATION_ANSWERING ||
	       state == CONVERSATION_STARTING || state == CONVERSATION_STARTED;
}

bool conversation_visible(const struct conversation *conversation) {
	const struct conversation *c = conversation;
	return (c->state == CONVERSATION_IDLE && c->user_length == 0) ||
	       (c->state == CONVERSATION_PROMPTING &&
		       c->prompt == GREETD_PROMPT_VISIBLE);
}
