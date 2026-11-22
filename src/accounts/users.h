#ifndef SWEETER_ACCOUNTS_USERS_H
#define SWEETER_ACCOUNTS_USERS_H

#include <pwd.h>
#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>

#include "accounts/user.h"

struct config_list;

enum {
	// what fits the switcher beside the power buttons
	USERS_MAX = 8,
	USERS_DEFS_MAX = 64 * 1024,
};

// the logins the switcher offers, sorted
struct users {
	struct user list[USERS_MAX];
	size_t count;
	size_t dropped;
	// the uid range the list was read with
	uid_t min;
	uid_t max;
};

void users_parse_defs(const char *text, size_t length, uid_t *min, uid_t *max);

// within the uid range or homed's, with a login shell, and not hidden
bool users_keep(const struct passwd *account, uid_t min, uid_t max,
	const struct config_list *hide);

// in login order, a full list keeps the first USERS_MAX logins
void users_add(struct users *users, const struct passwd *account);

// main thread, as getpwent is not reentrant, logs what it finds
void users_load(struct users *users, const struct config_list *hide);

// the index of a listed login, or users->count
size_t users_find(const struct users *users, const char *login);

// listed, or past a full list's cap and kept by the same filter
bool users_passes(const struct users *users, const char *login,
	const struct config_list *hide);

// the login step when the list is off, so nothing names a user
const char *users_initial(const struct users *users, bool listed,
	const char *remembered, const char *configured);

#endif
