#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config/config.h"
#include "config/internal.h"
#include "log.h"
#include "sessions/exec.h"
#include "utf8.h"

static const struct config_blob blob_default = {
	.color = {0x3b, 0x4a, 0x6b, 0xff},
	.x = 50,
	.y = 50,
	.size = 30,
};

// the mockup's palette; panel and border carry its alpha. The layered scene
// is the mockup's backdrop as it reaches the screen, its vignette included
static const struct config defaults = {
	.background =
		{
			.mode = BACKGROUND_LAYERED,
			.color = {0x23, 0x26, 0x2e, 0xff},
			.gradient =
				{
					.top_left = {0x26, 0x2a, 0x35, 0xff},
					.top_right = {0x2a, 0x2d, 0x3a, 0xff},
					.bottom_left = {0x2a, 0x2d, 0x3a, 0xff},
					.bottom_right = {0x24, 0x26, 0x2f,
						0xff},
				},
			.radial =
				{
					.center = {0x26, 0x29, 0x35, 0xff},
					.edge = {0x1f, 0x22, 0x2b, 0xff},
					.center_x = 50,
					.center_y = 50,
					.radius = 100,
				},
			.layered =
				{
					.base = BACKGROUND_RADIAL,
					.blob_count = 3,
					.blob =
						{
							{{0x2c, 0x36, 0x4c,
								 0xff},
								18, 22, 30},
							{{0x34, 0x2d, 0x4b,
								 0xff},
								85, 80, 32},
							{{0x25, 0x3d, 0x45,
								 0xff},
								75, 15, 25},
						},
				},
			.image = {.path = "",
				.fit = FIT_FILL,
				.dim = 35,
				.blur = 24},
		},
	.clock = {.enabled = true, .format = "%H:%M"},
	.date = {.enabled = true, .format = "%A, %B %-d"},
	// loginctl lost these verbs in systemd 262; elogind sets loginctl here
	.power = {.suspend = "systemctl suspend",
		.reboot = "systemctl reboot",
		.shutdown = "systemctl poweroff",
		.idle_suspend_battery = 20},
	.accounts = {.list = true},
	.session = {.console = true},
	.state = {.dir = "/var/cache/sweeter"},
	.input = {.reveal_toggle = true},
	.status = {.battery = true, .wifi = true},
	.theme =
		{
			.font = "Inter, sans-serif",
			.clock_font = "Inter, sans-serif Light",
			.text = {0xe6, 0xe8, 0xee, 0xff},
			.muted = {0x9a, 0xa1, 0xb0, 0xff},
			.dim = {0x6c, 0x73, 0x85, 0xff},
			.panel = {0x28, 0x2c, 0x36, 0x9e},
			.menu = {0x28, 0x2c, 0x36, 0xff},
			.border = {0xff, 0xff, 0xff, 0x14},
			.field = {0x1f, 0x22, 0x29, 0xff},
			.accent = {0x7a, 0xa2, 0xf7, 0xff},
			.accent2 = {0x9d, 0x8c, 0xf5, 0xff},
			.ok = {0x9e, 0xce, 0x6a, 0xff},
			.warning = {0xe0, 0xaf, 0x68, 0xff},
			.error = {0xf7, 0x76, 0x8e, 0xff},
		},
};

static const char *const modes[] = {
	"solid", "gradient", "radial", "layered", "image", NULL};
// a layered background cannot be its own base
static const char *const bases[] = {"solid", "gradient", "radial", NULL};

static const char *const fits[] = {"fill", "fit", "center", "stretch", NULL};

// enum fields are written as an int
static_assert(sizeof(enum background_mode) == sizeof(int), "enum size");
static_assert(sizeof(enum background_fit) == sizeof(int), "enum size");

#define FIELD(field) offsetof(struct config, field)
#define KEY(path, type, field) {path, type, FIELD(field), 0, 0, 0, NULL}
#define INT(path, field, min, max)                                             \
	{path, CONFIG_INT, FIELD(field), 0, min, max, NULL}
#define ENUM(path, field, names)                                               \
	{path, CONFIG_ENUM, FIELD(field), 0, 0, 0, names}
#define BLOB(path, type, field, min, max)                                      \
	{path, type, FIELD(background.layered.blob[0].field),                  \
		sizeof(struct config_blob), min, max, NULL}

static const struct config_key keys[] = {
	ENUM("background.mode", background.mode, modes),
	KEY("background.color", CONFIG_COLOR, background.color),
	KEY("background.gradient.top_left", CONFIG_COLOR,
		background.gradient.top_left),
	KEY("background.gradient.top_right", CONFIG_COLOR,
		background.gradient.top_right),
	KEY("background.gradient.bottom_left", CONFIG_COLOR,
		background.gradient.bottom_left),
	KEY("background.gradient.bottom_right", CONFIG_COLOR,
		background.gradient.bottom_right),
	KEY("background.radial.center", CONFIG_COLOR, background.radial.center),
	KEY("background.radial.edge", CONFIG_COLOR, background.radial.edge),
	INT("background.radial.center_x", background.radial.center_x, 0, 100),
	INT("background.radial.center_y", background.radial.center_y, 0, 100),
	INT("background.radial.radius", background.radial.radius, 1, 200),
	ENUM("background.layered.base", background.layered.base, bases),
	BLOB("background.layered.blob.color", CONFIG_COLOR, color, 0, 0),
	BLOB("background.layered.blob.x", CONFIG_INT, x, 0, 100),
	BLOB("background.layered.blob.y", CONFIG_INT, y, 0, 100),
	BLOB("background.layered.blob.size", CONFIG_INT, size, 1, 100),
	KEY("background.image.path", CONFIG_PATH, background.image.path),
	ENUM("background.image.fit", background.image.fit, fits),
	INT("background.image.dim", background.image.dim, 0, 100),
	INT("background.image.blur", background.image.blur, 0, 100),
	KEY("clock.enabled", CONFIG_BOOL, clock.enabled),
	KEY("clock.format", CONFIG_STRING, clock.format),
	KEY("date.enabled", CONFIG_BOOL, date.enabled),
	KEY("date.format", CONFIG_STRING, date.format),
	KEY("accounts.list", CONFIG_BOOL, accounts.list),
	KEY("accounts.default", CONFIG_STRING, accounts.default_user),
	KEY("accounts.hide", CONFIG_LIST, accounts.hide),
	KEY("accounts.avatar_dir", CONFIG_PATH, accounts.avatar_dir),
	KEY("session.default", CONFIG_STRING, session.default_session),
	KEY("session.command", CONFIG_COMMAND, session.command),
	KEY("session.console", CONFIG_BOOL, session.console),
	KEY("power.suspend", CONFIG_COMMAND, power.suspend),
	KEY("power.reboot", CONFIG_COMMAND, power.reboot),
	KEY("power.shutdown", CONFIG_COMMAND, power.shutdown),
	// a day at most, and in milliseconds within 32 bits
	INT("power.idle_suspend_battery", power.idle_suspend_battery, 0, 1440),
	INT("power.idle_suspend_ac", power.idle_suspend_ac, 0, 1440),
	KEY("state.dir", CONFIG_PATH, state.dir),
	KEY("input.reveal_toggle", CONFIG_BOOL, input.reveal_toggle),
	KEY("output.main", CONFIG_STRING, output.main),
	INT("output.zoom", output.zoom, 0, 300),
	KEY("status.battery", CONFIG_BOOL, status.battery),
	KEY("status.wifi", CONFIG_BOOL, status.wifi),
	KEY("theme.font", CONFIG_STRING, theme.font),
	KEY("theme.clock_font", CONFIG_STRING, theme.clock_font),
	KEY("theme.text", CONFIG_COLOR, theme.text),
	KEY("theme.muted", CONFIG_COLOR, theme.muted),
	KEY("theme.dim", CONFIG_COLOR, theme.dim),
	KEY("theme.panel", CONFIG_COLOR, theme.panel),
	KEY("theme.menu", CONFIG_COLOR, theme.menu),
	KEY("theme.border", CONFIG_COLOR, theme.border),
	KEY("theme.field", CONFIG_COLOR, theme.field),
	KEY("theme.accent", CONFIG_COLOR, theme.accent),
	KEY("theme.accent2", CONFIG_COLOR, theme.accent2),
	KEY("theme.ok", CONFIG_COLOR, theme.ok),
	KEY("theme.warning", CONFIG_COLOR, theme.warning),
	KEY("theme.error", CONFIG_COLOR, theme.error),
};

#undef BLOB
#undef ENUM
#undef INT
#undef KEY
#undef FIELD

static const char blob_array[] = "background.layered.blob";

static const size_t key_count = sizeof keys / sizeof keys[0];

void config_defaults(struct config *config) {
	*config = defaults;
}

const struct config_key *config_key_find(const char *path, size_t length) {
	for (size_t i = 0; i < key_count; i++) {
		if (strlen(keys[i].path) == length &&
			memcmp(keys[i].path, path, length) == 0) {
			return &keys[i];
		}
	}
	return NULL;
}

bool config_key_in_table(const char *path, size_t length) {
	for (size_t i = 0; i < key_count; i++) {
		if (strlen(keys[i].path) > length &&
			memcmp(keys[i].path, path, length) == 0 &&
			keys[i].path[length] == '.') {
			return true;
		}
	}
	return false;
}

bool config_key_is_array(const char *path, size_t length) {
	return length == sizeof blob_array - 1 &&
	       memcmp(path, blob_array, length) == 0;
}

void config_blobs_reset(struct config *config, int32_t count) {
	assert(count >= 0 && count <= CONFIG_BLOBS_MAX);
	config->background.layered.blob_count = count;
	// unused blobs are zero, so equal configs compare equal byte for byte
	for (int32_t i = 0; i < CONFIG_BLOBS_MAX; i++) {
		config->background.layered.blob[i] =
			i < count ? blob_default : (struct config_blob){0};
	}
}

void config_list_reset(struct config *config, const struct config_key *key) {
	assert(key->type == CONFIG_LIST);
	memset((char *)config + key->offset, 0, sizeof(struct config_list));
}

static int hex(char c) {
	if (c >= '0' && c <= '9') {
		return c - '0';
	}
	if (c >= 'a' && c <= 'f') {
		return c - 'a' + 10;
	}
	if (c >= 'A' && c <= 'F') {
		return c - 'A' + 10;
	}
	return -1;
}

static bool parse_color(const char *text, size_t length, struct color *out) {
	if ((length != 7 && length != 9) || text[0] != '#') {
		return false;
	}
	uint8_t channels[4] = {0, 0, 0, 0xff};
	for (size_t i = 1; i < length; i += 2) {
		int high = hex(text[i]);
		int low = hex(text[i + 1]);
		if (high < 0 || low < 0) {
			return false;
		}
		channels[i / 2] = (uint8_t)(high * 16 + low);
	}
	*out = (struct color){
		channels[0], channels[1], channels[2], channels[3]};
	return true;
}

static bool parse_bool(const char *text, size_t length, bool *out) {
	if (length == 4 && memcmp(text, "true", 4) == 0) {
		*out = true;
		return true;
	}
	if (length == 5 && memcmp(text, "false", 5) == 0) {
		*out = false;
		return true;
	}
	return false;
}

// the text is logged, drawn and sent to greetd, so no controls
static bool parse_text(
	const char *text, size_t length, char *out, size_t size) {
	if (length >= size || !utf8_is_plain(text, length)) {
		return false;
	}
	memcpy(out, text, length);
	// zeroed past the end, so two equal configs compare equal byte for byte
	memset(out + length, 0, size - length);
	return true;
}

// TOML integers arrive as text too, so both sources share this parser
static bool parse_int(const struct config_key *key, const char *text,
	size_t length, int32_t *out) {
	char digits[16];
	if (length == 0 || length >= sizeof digits ||
		(text[0] != '-' && (text[0] < '0' || text[0] > '9'))) {
		return false;
	}
	memcpy(digits, text, length);
	digits[length] = '\0';
	char *end = NULL;
	errno = 0;
	long value = strtol(digits, &end, 10);
	if (errno != 0 || end != digits + length || value < key->min ||
		value > key->max) {
		return false;
	}
	*out = (int32_t)value;
	return true;
}

static bool parse_enum(const struct config_key *key, const char *text,
	size_t length, void *out) {
	for (int i = 0; key->names[i]; i++) {
		if (strlen(key->names[i]) == length &&
			memcmp(text, key->names[i], length) == 0) {
			memcpy(out, &i, sizeof i);
			return true;
		}
	}
	return false;
}

static bool parse_command(const char *text, size_t length, char *out) {
	struct command command;
	return exec_split(text, length, &command) &&
	       parse_text(text, length, out, CONFIG_COMMAND_SIZE);
}

// each item appends; the walker resets the list first
static bool parse_item(
	const char *text, size_t length, struct config_list *list) {
	if (list->count >= CONFIG_LIST_MAX ||
		!parse_text(text, length, list->items[list->count],
			CONFIG_STRING_SIZE)) {
		return false;
	}
	list->count++;
	return true;
}

// ~/ means nothing to the greeter user, who has no home
static bool parse_path(const char *text, size_t length, char *out) {
	return (length == 0 || text[0] == '/') &&
	       parse_text(text, length, out, CONFIG_PATH_SIZE);
}

static_assert(CONFIG_STRING_SIZE == 128, "update the string message");
static_assert(CONFIG_PATH_SIZE == 256, "update the path message");
static_assert(CONFIG_COMMAND_SIZE == 1024, "update the command message");
static_assert(CONFIG_LIST_MAX == 16, "update the list message");

static const char *expected(enum config_type type) {
	switch (type) {
	case CONFIG_BOOL:
		return "true or false";
	case CONFIG_COLOR:
		return "\"#rrggbb\" or \"#rrggbbaa\"";
	case CONFIG_STRING:
		return "a string of at most 127 bytes of UTF-8 without control "
		       "characters";
	case CONFIG_COMMAND:
		return "a command line of at most 1023 bytes of UTF-8 without "
		       "control characters, quoted as a desktop entry's Exec";
	case CONFIG_PATH:
		return "an empty or absolute path of at most 255 bytes of "
		       "UTF-8 "
		       "without control characters";
	case CONFIG_LIST:
		return "an array of at most 16 strings of at most 127 bytes of "
		       "UTF-8 without control characters";
	case CONFIG_INT:
	case CONFIG_ENUM:
		break;
	}
	return "a valid value";
}

bool config_key_fail(
	const struct config_key *key, char *error, size_t error_size) {
	if (key->type == CONFIG_INT) {
		snprintf(error, error_size,
			"%s: expected an integer from %d to %d", key->path,
			key->min, key->max);
		return false;
	}
	if (key->type != CONFIG_ENUM) {
		snprintf(error, error_size, "%s: expected %s", key->path,
			expected(key->type));
		return false;
	}
	// truncation only shortens the message
	int length =
		snprintf(error, error_size, "%s: expected one of", key->path);
	for (int i = 0;
		key->names[i] && length >= 0 && (size_t)length < error_size;
		i++) {
		length += snprintf(error + length, error_size - (size_t)length,
			"%s \"%s\"", i > 0 ? "," : "", key->names[i]);
	}
	return false;
}

static bool parse(const struct config_key *key, const char *value,
	size_t length, void *field) {
	switch (key->type) {
	case CONFIG_BOOL:
		return parse_bool(value, length, field);
	case CONFIG_INT:
		return parse_int(key, value, length, field);
	case CONFIG_ENUM:
		return parse_enum(key, value, length, field);
	case CONFIG_COLOR:
		return parse_color(value, length, field);
	case CONFIG_STRING:
		return parse_text(value, length, field, CONFIG_STRING_SIZE);
	case CONFIG_COMMAND:
		return parse_command(value, length, field);
	case CONFIG_PATH:
		return parse_path(value, length, field);
	case CONFIG_LIST:
		return parse_item(value, length, field);
	}
	return false;
}

bool config_key_set(struct config *config, const struct config_key *key,
	size_t index, const char *value, size_t length, char *error,
	size_t error_size) {
	assert(index == 0 || (key->stride && index < CONFIG_BLOBS_MAX));
	char *field = (char *)config + key->offset + index * key->stride;
	return parse(key, value, length, field) ||
	       config_key_fail(key, error, error_size);
}

bool config_set(struct config *config, const char *key, size_t key_length,
	const char *value, char *error, size_t error_size) {
	const struct config_key *found = config_key_find(key, key_length);
	if (!found) {
		snprintf(error, error_size, "%.*s: unknown key",
			(int)key_length, key);
		return false;
	}
	if (found->stride || found->type == CONFIG_LIST) {
		snprintf(error, error_size,
			"%s: can only be set in the config file", found->path);
		return false;
	}
	return config_key_set(
		config, found, 0, value, strlen(value), error, error_size);
}

static void log_key(const struct config_key *key, const void *field) {
	switch (key->type) {
	case CONFIG_BOOL:
		log_debug("config %s=%s", key->path,
			*(const bool *)field ? "true" : "false");
		break;
	case CONFIG_INT:
		log_debug("config %s=%d", key->path, *(const int32_t *)field);
		break;
	case CONFIG_ENUM: {
		int value = 0;
		memcpy(&value, field, sizeof value);
		log_debug("config %s=%s", key->path, key->names[value]);
		break;
	}
	case CONFIG_COLOR: {
		const struct color *c = field;
		log_debug("config %s=#%02x%02x%02x%02x", key->path, c->red,
			c->green, c->blue, c->alpha);
		break;
	}
	case CONFIG_STRING:
	case CONFIG_COMMAND:
	case CONFIG_PATH:
		log_debug("config %s=\"%s\"", key->path, (const char *)field);
		break;
	case CONFIG_LIST: {
		const struct config_list *list = field;
		for (int32_t i = 0; i < list->count; i++) {
			log_debug("config %s[%d]=\"%s\"", key->path, i,
				list->items[i]);
		}
		break;
	}
	}
}

void config_log(const struct config *config) {
	for (size_t i = 0; i < key_count; i++) {
		int32_t count = keys[i].stride
					? config->background.layered.blob_count
					: 1;
		for (int32_t j = 0; j < count; j++) {
			log_key(&keys[i], (const char *)config +
						  keys[i].offset +
						  (size_t)j * keys[i].stride);
		}
	}
}
