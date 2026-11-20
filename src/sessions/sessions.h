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
	// session.default's, or the first
	size_t preferred;
	bool fallback;
};

bool sessions_load(struct sessions *sessions, const char *data_dirs,
	const char *command, const char *preferred);

// id's session when there is one, else the preferred; id may be NULL
void sessions_remembered(struct sessions *sessions, const char *id);

// NULL when there is none
const struct session *sessions_chosen(const struct sessions *sessions);

#endif
