#ifndef SWEETGREET_SESSIONS_ENTRY_H
#define SWEETGREET_SESSIONS_ENTRY_H

#include <stdbool.h>
#include <stddef.h>

enum {
	ENTRY_TEXT_SIZE = 128,
	ENTRY_EXEC_SIZE = 1024,
	ENTRY_PATH_SIZE = 256,
};

// what a session needs from its desktop entry, every text plain
struct entry {
	char name[ENTRY_TEXT_SIZE];
	char desktops[ENTRY_TEXT_SIZE];
	char exec[ENTRY_EXEC_SIZE];
	char try_exec[ENTRY_PATH_SIZE];
	bool hidden;
};

bool entry_parse(const char *text, size_t length, struct entry *entry);

#endif
