#ifndef SWEETGREET_ACCOUNTS_USER_H
#define SWEETGREET_ACCOUNTS_USER_H

#include <limits.h>
#include <stdbool.h>
#include <stddef.h>

enum { USER_NAME_SIZE = 256 };

// what the card shows about the chosen login
struct user {
	// the GECOS full name, else the login
	char name[USER_NAME_SIZE];
	// empty while the field asks for it
	char login[LOGIN_NAME_MAX];
};

bool user_fill(
	struct user *user, const char *login, size_t length, const char *gecos);

void user_lookup(struct user *user, const char *login, size_t length);

#endif
