#ifndef SWEETGREET_GREETD_CONVERSATION_H
#define SWEETGREET_GREETD_CONVERSATION_H

#include <limits.h>
#include <stdbool.h>
#include <stddef.h>

#include "greetd/reply.h"
#include "greetd/socket.h"

struct secret;
struct sessions;

// a text shown on screen; longer ones are cut, and ellipsized when drawn
enum { CONVERSATION_TEXT_SIZE = 512 };

enum conversation_state {
	// no session; the field asks for the login when no user is known
	CONVERSATION_IDLE,
	CONVERSATION_CREATING,
	// waiting for the user's answer to a visible or secret prompt
	CONVERSATION_PROMPTING,
	CONVERSATION_ANSWERING,
	CONVERSATION_STARTING,
	// greetd scheduled the session; the greeter exits
	CONVERSATION_STARTED,
	CONVERSATION_CANCELLING,
};

struct conversation {
	struct greetd_socket socket;
	enum conversation_state state;
	// the prompt being answered, visible or secret, and its text as one
	// plain line without the trailing colon
	enum greetd_reply_type prompt;
	char prompt_text[CONVERSATION_TEXT_SIZE];
	char note[CONVERSATION_TEXT_SIZE];
	bool note_error;
	// why nobody can log in, NULL while connected or not yet tried
	const char *offline;
	// empty while the field asks for it
	char user[LOGIN_NAME_MAX];
	size_t user_length;
	// Escape forgets a typed login and keeps a configured one
	bool user_typed;
	// Escape came, and the conversation cancels at the next chance
	bool escaped;
	// the cancel in flight starts over at the first prompt
	bool again;
	// greetd refused an answer; the caller takes it to show the failure
	bool refused;
	// the chosen one starts once authenticated
	const struct sessions *sessions;
};

// user may be empty; nothing is sent before conversation_connect
void conversation_init(struct conversation *conversation, const char *user,
	const struct sessions *sessions);

void conversation_connect(struct conversation *conversation, const char *path);

void conversation_finish(struct conversation *conversation);

// what poll should wait for on conversation->socket.fd
short conversation_events(const struct conversation *conversation);

// the socket's revents, the state may now be CONVERSATION_STARTED
void conversation_ready(struct conversation *conversation, short revents);

// Enter: true when the text was taken, and the caller wipes it
bool conversation_submit(
	struct conversation *conversation, const struct secret *text);

// true when the Escape cancels the conversation rather than clearing the
// field
bool conversation_escape(struct conversation *conversation);

// an answer is with greetd, so the field must not change
bool conversation_checking(const struct conversation *conversation);

// the field asks for something that is not secret: the login or a visible
// prompt
bool conversation_visible(const struct conversation *conversation);

#endif
