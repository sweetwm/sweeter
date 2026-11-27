#ifndef SWEETER_SESSIONS_SESSIONS_H
#define SWEETER_SESSIONS_SESSIONS_H

#include <stdbool.h>
#include <stddef.h>

#include "sessions/entry.h"
#include "sessions/exec.h"

enum { SESSIONS_MAX = 16 };

// the console's id, which no file name can take
#define SESSIONS_CONSOLE_ID "/console"

struct session {
	char id[ENTRY_TEXT_SIZE];
	struct entry entry;
	// the login's shell on the VT, with no entry to run
	bool console;
};

struct sessions {
	// sorted by name, then the console
	struct session list[SESSIONS_MAX + 1];
	size_t count;
	size_t chosen;
	// session.default's, or the first
	size_t preferred;
	bool fallback;
	// chosen in the menu at the login step, kept for the login typed next
	bool picked;
};

// the console comes last, and always when nothing else is found
bool sessions_load(struct sessions *sessions, const char *data_dirs,
	const char *command, const char *preferred, bool console);

// --preview's: the names in their order, then the console as configured
bool sessions_sample(struct sessions *sessions,
	const char (*names)[ENTRY_TEXT_SIZE], size_t count,
	const char *preferred, bool console);

// id's session when there is one, else the preferred; id may be NULL
void sessions_remembered(struct sessions *sessions, const char *id);

// NULL when there is none
const struct session *sessions_chosen(const struct sessions *sessions);

// what session runs for login: its Exec, or the console's shell
bool sessions_command(const struct session *session, const char *login,
	struct command *command);

#endif
