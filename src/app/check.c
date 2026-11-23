#include <inttypes.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include "accounts/users.h"
#include "app/app.h"
#include "fs/file.h"
#include "image/image.h"
#include "log.h"
#include "power/power.h"
#include "sessions/sessions.h"
#include "state/state.h"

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

// the same read and header checks the worker does, without decoding
static bool image_ok(const char *path) {
	if (!path[0]) {
		log_error("background.image.path is empty");
		return false;
	}
	char error[256] = "";
	char *data = NULL;
	size_t length = 0;
	enum file_result result = file_read(
		path, IMAGE_FILE_MAX, &data, &length, error, sizeof error);
	uint32_t width = 0;
	uint32_t height = 0;
	enum image_format format =
		result == FILE_OK ? image_probe((const unsigned char *)data,
					    length, &width, &height)
				  : IMAGE_UNKNOWN;
	free(data);
	if (result == FILE_MISSING) {
		log_error("background.image.path %s: no such file", path);
	} else if (result != FILE_OK) {
		log_error("background.image.path %s: %s", path, error);
	} else if (format == IMAGE_UNKNOWN) {
		log_error("background.image.path %s: not a PNG or JPEG image",
			path);
	} else if (!image_fits(width, height)) {
		image_limit_error(width, height, error, sizeof error);
		log_error("background.image.path %s: %s", path, error);
	} else {
		return true;
	}
	return false;
}

// a missing or unwritable directory only costs the cache, so it warns; who
// runs --check may not be the greeter user
static bool state_dir_ok(const char *dir) {
	struct stat info;
	if (!dir[0]) {
		log_info("state.dir is empty; no cache");
	} else if (stat(dir, &info) != 0) {
		log_warn("state.dir %s: %m; the greeter tries to create it",
			dir);
	} else if (!S_ISDIR(info.st_mode)) {
		log_error("state.dir %s is not a directory", dir);
		return false;
	} else if (access(dir, W_OK) != 0) {
		log_warn("state.dir %s is not writable by this user", dir);
	}
	return true;
}

bool app_check(const struct config *config, bool config_ok) {
	bool ok = config_ok;
	ok &= socket_ok();
	ok &= avatar_dir_ok(config->accounts.avatar_dir);
	ok &= state_dir_ok(config->state.dir);
	if (config->background.mode == BACKGROUND_IMAGE) {
		ok &= image_ok(config->background.image.path);
	}
	// none found is logged but not a failure: a build host has none
	struct sessions sessions;
	ok &= sessions_load(&sessions, getenv("XDG_DATA_DIRS"),
		config->session.command, config->session.default_session,
		config->session.console);
	for (size_t i = 0; i < sessions.count; i++) {
		const struct session *s = &sessions.list[i];
		log_info("session %s: %s",
			s->id[0] ? s->id : "(session.command)", s->entry.name);
	}
	// passwd logins, never typed ones; an unreadable state only warns
	struct users users;
	users_load(&users, &config->accounts.hide);
	for (size_t i = 0; i < users.count; i++) {
		log_info(
			"user %s: %s", users.list[i].login, users.list[i].name);
	}
	if (!config->accounts.list && config->accounts.default_user[0]) {
		log_warn("accounts.default is not used while accounts.list is "
			 "false");
	}
	struct state state;
	state_load(&state, config->state.dir);
	// an empty command hides its button on purpose, a missing one is
	// likely a typo
	struct power power = {.timer_fd = -1, .failed = POWER_ACTIONS};
	ok &= power_load(&power, config);
	if (!ok) {
		log_error("--check found problems");
		return false;
	}
	log_info("--check found no problems");
	return true;
}
