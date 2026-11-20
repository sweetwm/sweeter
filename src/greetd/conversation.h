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
	// no session; one is created on submit, so nothing waits at a PAM
	// prompt while the user types; the field asks for the login when none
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
	enum greetd_reply_type prompt;
	char prompt_text[CONVERSATION_TEXT_SIZE];
	char note[CONVERSATION_TEXT_SIZE];
	bool note_error;
	const char *offline;
	char user[LOGIN_NAME_MAX];
	size_t user_length;
	bool user_typed;
	bool escaped;
	bool refused;
	unsigned answers;
	// the field's text, held for the first secret prompt and wiped there
	struct secret *answer;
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

// Enter: true when the text was taken; it is wiped once sent, or held for
// the first secret prompt while greetd creates the session
bool conversation_submit(
	struct conversation *conversation, struct secret *text);

bool conversation_switch(
	struct conversation *conversation, const char *login, size_t length);

bool conversation_escape(struct conversation *conversation);

// a submit is with greetd, so the field must not change
bool conversation_checking(const struct conversation *conversation);

bool conversation_visible(const struct conversation *conversation);

#endif
