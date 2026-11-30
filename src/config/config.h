#ifndef SWEETER_CONFIG_CONFIG_H
#define SWEETER_CONFIG_CONFIG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CONFIG_PATH_DEFAULT "/etc/sweeter/config.toml"

enum {
	CONFIG_MAX_BYTES = 64 * 1024,
	CONFIG_ERROR_SIZE = 256,
	CONFIG_STRING_SIZE = 128,
	CONFIG_COMMAND_SIZE = 1024,
	CONFIG_PATH_SIZE = 256,
	// the status line's text about a refused file
	CONFIG_NOTICE_SIZE = CONFIG_ERROR_SIZE + 32,
	CONFIG_BLOBS_MAX = 4,
	CONFIG_LIST_MAX = 16,
};

// background.layered.base takes the first three
enum background_mode {
	BACKGROUND_SOLID,
	BACKGROUND_GRADIENT,
	BACKGROUND_RADIAL,
	BACKGROUND_LAYERED,
	BACKGROUND_IMAGE,
};

enum background_fit {
	FIT_FILL,
	FIT_FIT,
	FIT_CENTER,
	FIT_STRETCH,
};

struct color {
	uint8_t red;
	uint8_t green;
	uint8_t blue;
	uint8_t alpha;
};

struct config_gradient {
	struct color top_left;
	struct color top_right;
	struct color bottom_left;
	struct color bottom_right;
};

// positions and sizes are percent of the output, so circles follow its shape
struct config_radial {
	struct color center;
	struct color edge;
	int32_t center_x;
	int32_t center_y;
	int32_t radius;
};

// fades from its colour, alpha included, to nothing
struct config_blob {
	struct color color;
	int32_t x;
	int32_t y;
	int32_t size;
};

struct config_image {
	char path[CONFIG_PATH_SIZE];
	enum background_fit fit;
	// percent of black over the image
	int32_t dim;
	// logical pixels
	int32_t blur;
};

// a TOML array of strings; unused items are zero
struct config_list {
	int32_t count;
	char items[CONFIG_LIST_MAX][CONFIG_STRING_SIZE];
};

struct config {
	struct {
		enum background_mode mode;
		// the first frame, and what shows around a fitted image
		struct color color;
		struct config_gradient gradient;
		struct config_radial radial;
		struct {
			enum background_mode base;
			int32_t blob_count;
			struct config_blob blob[CONFIG_BLOBS_MAX];
		} layered;
		struct config_image image;
	} background;
	struct {
		bool enabled;
		// strftime
		char format[CONFIG_STRING_SIZE];
	} clock, date;
	struct {
		// false shows no switcher and starts at the login step
		bool list;
		char default_user[CONFIG_STRING_SIZE];
		struct config_list hide;
		char avatar_dir[CONFIG_PATH_SIZE];
	} accounts;
	struct {
		char default_session[CONFIG_STRING_SIZE];
		char command[CONFIG_COMMAND_SIZE];
		bool console;
	} session;
	struct {
		// Exec lines, run without a shell, empty hides the button
		char suspend[CONFIG_COMMAND_SIZE];
		char reboot[CONFIG_COMMAND_SIZE];
		char shutdown[CONFIG_COMMAND_SIZE];
		// minutes without input, 0 for never
		int32_t idle_suspend_battery;
		int32_t idle_suspend_ac;
	} power;
	struct {
		// owned by the greeter user; the raster cache is cache/ in it
		char dir[CONFIG_PATH_SIZE];
	} state;
	struct {
		// the eye that shows a hidden answer; Pango keeps copies of it
		bool reveal_toggle;
	} input;
	struct {
		char main[CONFIG_STRING_SIZE];
		// percent, 0 for automatic, 100 or less for none
		int32_t zoom;
	} output;
	struct {
		// the battery's level in the status pill, where there is one
		bool battery;
		// the Wi-Fi link and its strength, where there is a wireless
		// interface
		bool wifi;
	} status;
	struct {
		// Pango font descriptions, such as "Inter, sans-serif Light"
		char font[CONFIG_STRING_SIZE];
		char clock_font[CONFIG_STRING_SIZE];
		struct color text;
		struct color muted;
		struct color dim;
		struct color panel;
		// the session menu and power tooltip; nothing blurs behind them
		struct color menu;
		struct color border;
		struct color field;
		struct color accent;
		struct color accent2;
		// a battery's level
		struct color ok;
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

bool config_load(struct config *config, const char *path, bool no_config,
	char notice[static CONFIG_NOTICE_SIZE]);

// applies each valid override and logs the rest, false if any was refused
bool config_override(struct config *config,
	const struct config_override *overrides, size_t count);

void config_log(const struct config *config);

#endif
