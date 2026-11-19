#include <stdlib.h>
#include <sys/stat.h>

#include "app/app.h"
#include "log.h"
#include "sessions/sessions.h"

// unset is fine: greetd sets it for the greeter, not for an admin's shell
static bool socket_ok(void) {
	const char *path = getenv("GREETD_SOCK");
	struct stat info;
	if (!path || !path[0]) {
		log_info("GREETD_SOCK is not set; greetd sets it for the "
			 "greeter");
		return true;
	}
	if (stat(path, &info) != 0) {
		log_error("GREETD_SOCK %s: %m", path);
		return false;
	}
	if (!S_ISSOCK(info.st_mode)) {
		log_error("GREETD_SOCK %s is not a socket", path);
		return false;
	}
	return true;
}

// a missing directory only means initials, but it is likely a typo
static bool avatar_dir_ok(const char *dir) {
	struct stat info;
	if (!dir[0]) {
		return true;
	}
	if (stat(dir, &info) != 0) {
		log_error("accounts.avatar_dir %s: %m", dir);
		return false;
	}
	if (!S_ISDIR(info.st_mode)) {
		log_error("accounts.avatar_dir %s is not a directory", dir);
		return false;
	}
	return true;
}

bool app_check(const struct config *config, bool config_ok) {
	bool ok = config_ok;
	ok &= socket_ok();
	ok &= avatar_dir_ok(config->accounts.avatar_dir);
	// none found is logged but not a failure: a build host has none
	struct sessions sessions;
	ok &= sessions_load(&sessions, getenv("XDG_DATA_DIRS"),
		config->session.command, config->session.default_session);
	for (size_t i = 0; i < sessions.count; i++) {
		const struct session *s = &sessions.list[i];
		log_info("session %s: %s",
			s->id[0] ? s->id : "(session.command)", s->entry.name);
	}
	if (!ok) {
		log_error("--check found problems");
		return false;
	}
	log_info("--check found no problems");
	return true;
}
