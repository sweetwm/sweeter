#include "accounts/user.h"

#include <pwd.h>
#include <string.h>

#include "utf8.h"

static bool take(char *out, size_t size, const char *text, size_t length) {
	if (length == 0 || length >= size || !utf8_is_plain(text, length)) {
		return false;
	}
	memcpy(out, text, length);
	out[length] = '\0';
	return true;
}

bool user_fill(struct user *user, const char *login, size_t length,
	const char *gecos) {
	*user = (struct user){0};
	if (!take(user->login, sizeof user->login, login, length)) {
		return false;
	}
	// the GECOS fields after the full name are office and phone numbers
	gecos = gecos ? gecos : "";
	if (!take(user->name, sizeof user->name, gecos, strcspn(gecos, ","))) {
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
