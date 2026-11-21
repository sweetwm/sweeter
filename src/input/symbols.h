#ifndef SWEETER_INPUT_SYMBOLS_H
#define SWEETER_INPUT_SYMBOLS_H

#include <stddef.h>

enum {
	SYMBOLS_GROUPS = 4,
	SYMBOLS_CODE_SIZE = 8,
};

struct symbols {
	char code[SYMBOLS_GROUPS][SYMBOLS_CODE_SIZE];
};

void symbols_parse(const char *keymap, size_t length, struct symbols *out);

#endif
