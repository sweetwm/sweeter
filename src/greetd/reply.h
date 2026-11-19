#ifndef SWEETGREET_GREETD_REPLY_H
#define SWEETGREET_GREETD_REPLY_H

#include <stdbool.h>
#include <stddef.h>

enum {
	// far past any greetd reply, a longer frame is a protocol error
	GREETD_REPLY_MAX = 16 * 1024,
	// past PAM_MAX_MSG_SIZE; a longer text is cut
	GREETD_TEXT_MAX = 1024,
};

enum greetd_reply_type {
	GREETD_SUCCESS,
	GREETD_ERROR,
	GREETD_AUTH_ERROR,
	// auth_message, by its auth_message_type
	GREETD_PROMPT_VISIBLE,
	GREETD_PROMPT_SECRET,
	GREETD_NOTE_INFO,
	GREETD_NOTE_ERROR,
};

struct greetd_reply {
	enum greetd_reply_type type;
	// the description or auth_message, decoded but not cleaned
	char text[GREETD_TEXT_MAX];
	size_t length;
};

// one reply payload; false for anything greetd-ipc(7) does not describe
bool greetd_reply_parse(
	const char *json, size_t length, struct greetd_reply *reply);

#endif
