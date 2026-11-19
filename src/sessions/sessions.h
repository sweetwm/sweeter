#ifndef SWEETGREET_SESSIONS_SESSIONS_H
#define SWEETGREET_SESSIONS_SESSIONS_H

#include <stdbool.h>
#include <stddef.h>

#include "sessions/entry.h"

enum { SESSIONS_MAX = 16 };

struct session {
	char id[ENTRY_TEXT_SIZE];
	struct entry entry;
};

struct sessions {
	// sorted by name
	struct session list[SESSIONS_MAX];
	size_t count;
	size_t chosen;
	bool fallback;
};

bool sessions_load(struct sessions *sessions, const char *data_dirs,
	const char *command, const char *preferred);

// NULL when there is none
const struct session *sessions_chosen(const struct sessions *sessions);

#endif
