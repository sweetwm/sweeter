#include "accounts/user.h"

#include <pwd.h>
#include <stdbool.h>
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

void user_lookup(struct user *user, const char *login, size_t length) {
	*user = (struct user){0};
	if (!take(user->login, sizeof user->login, login, length)) {
		return;
	}
	const struct passwd *account = getpwnam(user->login);
	// the GECOS fields after the full name are office and phone numbers
	const char *gecos =
		account && account->pw_gecos ? account->pw_gecos : "";
	if (!take(user->name, sizeof user->name, gecos, strcspn(gecos, ","))) {
		memcpy(user->name, user->login, length + 1);
	}
}
