#include "accounts/users.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "config/config.h"
#include "fs/file.h"
#include "log.h"

// shadow's defaults when login.defs does not say
static const uid_t uid_min = 1000;
static const uid_t uid_max = 60000;
// systemd-homed's fixed range, outside login.defs' on most systems
static const uid_t home_uid_min = 60001;
static const uid_t home_uid_max = 60513;

static bool blank(char c) {
	return c == ' ' || c == '\t' || c == '\r';
}

static bool number(const char *text, size_t length, uid_t *out) {
	char digits[16];
	if (length == 0 || length >= sizeof digits || text[0] < '0' ||
		text[0] > '9') {
		return false;
	}
	memcpy(digits, text, length);
	digits[length] = '\0';
	char *end = NULL;
	errno = 0;
	unsigned long value = strtoul(digits, &end, 10);
	if (errno != 0 || *end != '\0' || value > UINT32_MAX) {
		return false;
	}
	*out = (uid_t)value;
	return true;
}

// each line is a key, blanks and a value; comments start with #, which no
// key matches
void users_parse_defs(const char *text, size_t length, uid_t *min, uid_t *max) {
	for (size_t at = 0; at < length;) {
		const char *line = text + at;
		const char *newline = memchr(line, '\n', length - at);
		size_t size = newline ? (size_t)(newline - line) : length - at;
		at += size + 1;
		size_t i = 0;
		while (i < size && blank(line[i])) {
			i++;
		}
		size_t key = i;
		while (i < size && !blank(line[i])) {
			i++;
		}
		size_t key_length = i - key;
		while (i < size && blank(line[i])) {
			i++;
		}
		size_t value = i;
		while (i < size && !blank(line[i])) {
			i++;
		}
		uid_t *out = NULL;
		if (key_length == 7 && memcmp(line + key, "UID_MIN", 7) == 0) {
			out = min;
		} else if (key_length == 7 &&
			   memcmp(line + key, "UID_MAX", 7) == 0) {
			out = max;
		}
		uid_t parsed = 0;
		if (out && number(line + value, i - value, &parsed)) {
			*out = parsed;
		}
	}
}

bool users_keep(const struct passwd *account, uid_t min, uid_t max,
	const struct config_list *hide) {
	uid_t uid = account->pw_uid;
	bool homed = uid >= home_uid_min && uid <= home_uid_max;
	if (!account->pw_name || ((uid < min || uid > max) && !homed)) {
		return false;
	}
	const char *shell = account->pw_shell ? account->pw_shell : "";
	const char *program = strrchr(shell, '/');
	program = program ? program + 1 : shell;
	if (strcmp(program, "nologin") == 0 || strcmp(program, "false") == 0) {
		return false;
	}
	for (int32_t i = 0; i < hide->count; i++) {
		if (strcmp(hide->items[i], account->pw_name) == 0) {
			return false;
		}
	}
	return true;
}

void users_add(struct users *users, const struct passwd *account) {
	struct user user;
	if (!user_fill(&user, account->pw_name, strlen(account->pw_name),
		    account->pw_gecos)) {
		return;
	}
	size_t at = 0;
	while (at < users->count &&
		strcmp(users->list[at].login, user.login) < 0) {
		at++;
	}
	// two NSS sources can list a login twice
	if (at < users->count &&
		strcmp(users->list[at].login, user.login) == 0) {
		return;
	}
	if (users->count == USERS_MAX) {
		users->dropped++;
		if (at == USERS_MAX) {
			return;
		}
		users->count--;
	}
	memmove(&users->list[at + 1], &users->list[at],
		(users->count - at) * sizeof users->list[0]);
	users->list[at] = user;
	users->count++;
}

static void read_range(uid_t *min, uid_t *max) {
	*min = uid_min;
	*max = uid_max;
	char error[256] = "";
	char *defs = NULL;
	size_t length = 0;
	enum file_result result = file_read("/etc/login.defs", USERS_DEFS_MAX,
		&defs, &length, error, sizeof error);
	if (result == FILE_OK) {
		users_parse_defs(defs, length, min, max);
	} else if (result == FILE_FAILED) {
		log_warn("/etc/login.defs: %s", error);
	}
	free(defs);
	if (*min > *max) {
		log_warn("/etc/login.defs has UID_MIN above UID_MAX; using "
			 "%u to %u",
			uid_min, uid_max);
		*min = uid_min;
		*max = uid_max;
	}
}

void users_load(struct users *users, const struct config_list *hide) {
	*users = (struct users){0};
	read_range(&users->min, &users->max);
	uid_t min = users->min;
	uid_t max = users->max;
	setpwent();
	for (const struct passwd *account = getpwent(); account;
		account = getpwent()) {
		if (users_keep(account, min, max, hide)) {
			users_add(users, account);
		}
	}
	endpwent();
	if (users->dropped > 0) {
		log_warn("showing the first %d of %zu users; the others can "
			 "log in as Other user",
			USERS_MAX, users->count + users->dropped);
	}
	log_info("found %zu users with uids %u to %u and %u to %u (homed)",
		users->count, min, max, home_uid_min, home_uid_max);
}

size_t users_find(const struct users *users, const char *login) {
	size_t i = 0;
	while (i < users->count && strcmp(users->list[i].login, login) != 0) {
		i++;
	}
	return i;
}

bool users_passes(const struct users *users, const char *login,
	const struct config_list *hide) {
	if (users_find(users, login) < users->count) {
		return true;
	}
	// a complete list needs no lookup
	if (users->dropped == 0) {
		return false;
	}
	const struct passwd *account = getpwnam(login);
	return account && users_keep(account, users->min, users->max, hide);
}

const char *users_initial(const struct users *users, bool listed,
	const char *remembered, const char *configured) {
	if (!listed) {
		return "";
	}
	if (remembered[0] && users_find(users, remembered) < users->count) {
		return remembered;
	}
	if (configured[0]) {
		return configured;
	}
	return users->count > 0 ? users->list[0].login : "";
}
