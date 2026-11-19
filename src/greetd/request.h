#ifndef SWEETGREET_GREETD_REQUEST_H
#define SWEETGREET_GREETD_REQUEST_H

#include <stdbool.h>
#include <stddef.h>

enum {
	// holds the longest answer, every byte escaped, and the longest command
	GREETD_FRAME_MAX = 16 * 1024,
};

// one request with its length header, as it goes on the socket
struct greetd_frame {
	size_t length;
	char bytes[GREETD_FRAME_MAX];
};

// each returns false, with length 0, when the request does not fit

bool greetd_request_create(
	struct greetd_frame *frame, const char *user, size_t length);

// a NULL text sends no response, as info and error messages want
bool greetd_request_answer(
	struct greetd_frame *frame, const char *text, size_t length);

// every argument is shell-quoted, since greetd runs cmd through sh
bool greetd_request_start(struct greetd_frame *frame, const char *const *argv,
	size_t argc, const char *const *env, size_t envc);

bool greetd_request_cancel(struct greetd_frame *frame);

#endif
