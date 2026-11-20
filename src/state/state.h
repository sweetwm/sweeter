#ifndef SWEETGREET_STATE_STATE_H
#define SWEETGREET_STATE_STATE_H

#include <limits.h>
#include <stdbool.h>
#include <stddef.h>

#include "sessions/entry.h"

enum {
	STATE_SESSIONS_MAX = 16,
	STATE_FILE_MAX = 16 * 1024,
};

struct state_session {
	char login[LOGIN_NAME_MAX];
	// a session file's name without .desktop
	char id[ENTRY_TEXT_SIZE];
};

// the last login, and each login's last session, latest first
struct state {
	char user[LOGIN_NAME_MAX];
	struct state_session sessions[STATE_SESSIONS_MAX];
	size_t count;
};

bool state_parse(const char *text, size_t length, struct state *state);

// 0 when it does not fit
size_t state_format(const struct state *state, char *out, size_t size);

// NULL when nothing is remembered for login
const char *state_session(const struct state *state, const char *login);

void state_remember(struct state *state, const char *login, const char *id);

void state_load(struct state *state, const char *dir);

bool state_save(const struct state *state, const char *dir);

#endif
