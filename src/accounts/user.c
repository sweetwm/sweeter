#include "accounts/user.h"

#include <pwd.h>
#include <string.h>

#include "utf8.h"

bool user_fill(struct user *user, const char *login, size_t length,
	const char *gecos) {
	*user = (struct user){0};
	if (!utf8_copy_plain(user->login, sizeof user->login, login, length)) {
		return false;
	}
	// the GECOS fields after the full name are office and phone numbers
	gecos = gecos ? gecos : "";
	if (!utf8_copy_plain(user->name, sizeof user->name, gecos,
		    strcspn(gecos, ","))) {
		memcpy(user->name, user->login, length + 1);
	}
	return true;
}

// only a plain login reaches the passwd database
void user_lookup(struct user *user, const char *login, size_t length) {
	if (!user_fill(user, login, length, NULL)) {
		return;
	}
	const struct passwd *account = getpwnam(user->login);
	if (account) {
		user_fill(user, login, length, account->pw_gecos);
	}
}
