#ifndef SWEETGREET_CONFIG_CONFIG_H
#define SWEETGREET_CONFIG_CONFIG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CONFIG_PATH_DEFAULT "/etc/sweetgreet/config.toml"

enum {
	CONFIG_MAX_BYTES = 64 * 1024,
	CONFIG_ERROR_SIZE = 256,
	CONFIG_STRING_SIZE = 128,
	CONFIG_COMMAND_SIZE = 1024,
	CONFIG_PATH_SIZE = 256,
	// the status line's text about a refused file
	CONFIG_NOTICE_SIZE = CONFIG_ERROR_SIZE + 32,
};

struct color {
	uint8_t red;
	uint8_t green;
	uint8_t blue;
	uint8_t alpha;
};

struct config {
	struct {
		struct color color;
	} background;
	struct {
		bool enabled;
		// strftime
		char format[CONFIG_STRING_SIZE];
	} clock, date;
	struct {
		// the login preselected; empty asks for it
		char default_user[CONFIG_STRING_SIZE];
		// <dir>/<login> after AccountsService; empty for none
		char avatar_dir[CONFIG_PATH_SIZE];
	} accounts;
	struct {
		// a session file's name without .desktop, or its Name; empty
		// for the first
		char default_session[CONFIG_STRING_SIZE];
		// an Exec line, split by sessions/exec; used when no session
		// file is found
		char command[CONFIG_COMMAND_SIZE];
	} session;
	struct {
		// the eye that shows a hidden answer; Pango keeps copies of it
		bool reveal_toggle;
	} input;
	struct {
		// Pango font descriptions, such as "Inter, sans-serif Light"
		char font[CONFIG_STRING_SIZE];
		char clock_font[CONFIG_STRING_SIZE];
		struct color text;
		struct color muted;
		struct color dim;
		struct color panel;
		struct color border;
		struct color field;
		struct color accent;
		struct color accent2;
		struct color warning;
		struct color error;
	} theme;
};

// one --set or alias, with key and value pointing into argv
struct config_override {
	const char *flag;
	const char *key;
	size_t key_length;
	const char *value;
};

void config_defaults(struct config *config);

// all or nothing: a refused text leaves config as it was
bool config_parse(const char *text, size_t length, struct config *config,
	char *error, size_t error_size);

// applies one key given as flag text, through the same schema
bool config_set(struct config *config, const char *key, size_t key_length,
	const char *value, char *error, size_t error_size);

// a refused file leaves the defaults and a one-line notice for the status
// line, notice is empty otherwise
bool config_load(struct config *config, const char *path, bool no_config,
	char notice[static CONFIG_NOTICE_SIZE]);

// applies each valid override and logs the rest, false if any was refused
bool config_override(struct config *config,
	const struct config_override *overrides, size_t count);

void config_log(const struct config *config);

#endif
