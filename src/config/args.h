#ifndef SWEETER_CONFIG_ARGS_H
#define SWEETER_CONFIG_ARGS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "config/config.h"
#include "sessions/sessions.h"

enum {
	ARGS_OVERRIDE_MAX = 32,
	ARGS_PREVIEW_SIZE_MAX = 8192,
	// a preview's battery or Wi-Fi: the machine's own, or none at all
	PREVIEW_STATUS_OWN = -2,
	PREVIEW_STATUS_NONE = -1,
};

enum args_action {
	ARGS_RUN,
	ARGS_CHECK,
	ARGS_PREVIEW,
	ARGS_HELP,
	ARGS_VERSION,
};

// what the screen shows in a preview
enum preview_state {
	PREVIEW_IDLE,
	PREVIEW_TYPING,
	PREVIEW_REVEALED,
	PREVIEW_VISIBLE,
	PREVIEW_CHECKING,
	PREVIEW_FAILED,
	PREVIEW_CAPS,
	PREVIEW_INFO,
	PREVIEW_ERROR,
	PREVIEW_OFFLINE,
	PREVIEW_MENU,
	PREVIEW_USERS,
	// the power buttons focused, and a second layout
	PREVIEW_POWER,
	// shut down hovered and waiting for its second press
	PREVIEW_CONFIRM,
	PREVIEW_STATES,
};

extern const char *const preview_state_names[PREVIEW_STATES];

struct preview {
	const char *path;
	enum preview_state state;
	// the output's size in pixels, and its scale in 120ths
	int32_t width;
	int32_t height;
	uint32_t scale;
	// a percent, or PREVIEW_STATUS_*
	int32_t battery;
	bool charging;
	// lit arcs, 0 for not connected, or PREVIEW_STATUS_*
	int32_t wifi;
	// menu names in order, else the sessions found
	char session_names[SESSIONS_MAX][ENTRY_TEXT_SIZE];
	size_t session_count;
	// the picture for every login, else the usual sources
	const char *avatar;
};

struct args {
	enum args_action action;
	const char *config_path;
	bool no_config;
	struct preview preview;
	// false once an argument was logged and skipped
	bool ok;
	// in command-line order, so a later flag wins
	struct config_override overrides[ARGS_OVERRIDE_MAX];
	size_t override_count;
};

extern const char args_usage[];

// a bad argument is logged and skipped, never fatal
void args_parse(struct args *args, int argc, char **argv);

#endif
