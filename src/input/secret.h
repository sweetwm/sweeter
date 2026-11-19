#ifndef SWEETGREET_INPUT_SECRET_H
#define SWEETGREET_INPUT_SECRET_H

#include <stdbool.h>
#include <stddef.h>

// Linux-PAM's PAM_MAX_RESP_SIZE, so PAM never truncates what was typed
enum { SECRET_MAX = 512 };

// what the field holds, in its own mlocked page; bytes[length] is always NUL
struct secret {
	size_t length;
	char bytes[SECRET_MAX + 1];
};

struct secret *secret_create(void);

// wipes the bytes first, accepts NULL
void secret_destroy(struct secret *secret);

// all or nothing: false, and nothing added, past SECRET_MAX
bool secret_append(struct secret *secret, const char *text, size_t length);

// removes the last UTF-8 code point; false when already empty
bool secret_backspace(struct secret *secret);

void secret_clear(struct secret *secret);

#endif
