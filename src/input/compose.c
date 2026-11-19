#include "input/compose.h"

#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

#include "log.h"

// a FIFO among the Compose files would block the loop as xkbcommon reads it
static bool user_files_regular(void) {
	char paths[3][PATH_MAX] = {{0}};
	const char *file = getenv("XCOMPOSEFILE");
	const char *xdg = getenv("XDG_CONFIG_HOME");
	const char *home = getenv("HOME");
	// past PATH_MAX xkbcommon cannot open it either, so it is not checked
	int length[3] = {0};
	if (file) {
		length[0] = snprintf(paths[0], PATH_MAX, "%s", file);
	}
	if (xdg && xdg[0] == '/') {
		length[1] = snprintf(paths[1], PATH_MAX, "%s/XCompose", xdg);
	} else if (home) {
		length[1] = snprintf(
			paths[1], PATH_MAX, "%s/.config/XCompose", home);
	}
	if (home) {
		length[2] = snprintf(paths[2], PATH_MAX, "%s/.XCompose", home);
	}
	for (size_t i = 0; i < 3; i++) {
		struct stat info;
		if (length[i] > 0 && length[i] < PATH_MAX &&
			stat(paths[i], &info) == 0 && !S_ISREG(info.st_mode)) {
			log_warn("%s is not a regular file", paths[i]);
			return false;
		}
	}
	return true;
}

// the locale xkbcommon documents for Compose
static const char *compose_locale(void) {
	const char *names[] = {"LC_ALL", "LC_CTYPE", "LANG"};
	for (size_t i = 0; i < 3; i++) {
		const char *value = getenv(names[i]);
		if (value && value[0]) {
			return value;
		}
	}
	return "C";
}

struct xkb_compose_table *compose_load(struct xkb_context *xkb) {
	const char *locale = compose_locale();
	struct xkb_compose_table *table = NULL;
	if (user_files_regular()) {
		table = xkb_compose_table_new_from_locale(
			xkb, locale, XKB_COMPOSE_COMPILE_NO_FLAGS);
	}
	if (!table) {
		log_warn("no Compose table for locale \"%s\"; dead keys and "
			 "Compose type nothing",
			locale);
	}
	return table;
}
