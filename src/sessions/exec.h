#ifndef SWEETGREET_SESSIONS_EXEC_H
#define SWEETGREET_SESSIONS_EXEC_H

#include <stdbool.h>
#include <stddef.h>

enum {
	COMMAND_ARGS_MAX = 64,
	COMMAND_SIZE = 4096,
};

// argv points into bytes, so a command is never copied
struct command {
	size_t count;
	// NULL after the last
	const char *argv[COMMAND_ARGS_MAX + 1];
	char bytes[COMMAND_SIZE];
};

// a desktop entry Exec value split by its quoting rules, field codes
// removed; an empty text is a command of no arguments
bool exec_split(const char *text, size_t length, struct command *command);

#endif
