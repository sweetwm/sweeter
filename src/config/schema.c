#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "config/config.h"
#include "config/internal.h"
#include "log.h"
#include "sessions/exec.h"
#include "utf8.h"

// the mockup's palette; panel and border carry its alpha
static const struct config defaults = {
	.background = {.color = {0x23, 0x26, 0x2e, 0xff}},
	.clock = {.enabled = true, .format = "%H:%M"},
	.date = {.enabled = true, .format = "%A, %B %-d"},
	.theme =
		{
			.font = "Inter, sans-serif",
			.clock_font = "Inter, sans-serif Light",
			.text = {0xe6, 0xe8, 0xee, 0xff},
			.muted = {0x9a, 0xa1, 0xb0, 0xff},
			.panel = {0x28, 0x2c, 0x36, 0x9e},
			.border = {0xff, 0xff, 0xff, 0x14},
		},
};

#define KEY(path, type, field) {path, type, offsetof(struct config, field)}

static const struct config_key keys[] = {
	KEY("background.color", CONFIG_COLOR, background.color),
	KEY("clock.enabled", CONFIG_BOOL, clock.enabled),
	KEY("clock.format", CONFIG_STRING, clock.format),
	KEY("date.enabled", CONFIG_BOOL, date.enabled),
	KEY("date.format", CONFIG_STRING, date.format),
	KEY("accounts.default", CONFIG_STRING, accounts.default_user),
	KEY("session.command", CONFIG_COMMAND, session.command),
	KEY("theme.font", CONFIG_STRING, theme.font),
	KEY("theme.clock_font", CONFIG_STRING, theme.clock_font),
	KEY("theme.text", CONFIG_COLOR, theme.text),
	KEY("theme.muted", CONFIG_COLOR, theme.muted),
	KEY("theme.panel", CONFIG_COLOR, theme.panel),
	KEY("theme.border", CONFIG_COLOR, theme.border),
};

#undef KEY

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

static bool parse_command(const char *text, size_t length, char *out) {
	struct command command;
	return exec_split(text, length, &command) &&
	       parse_text(text, length, out, CONFIG_COMMAND_SIZE);
}

static_assert(CONFIG_STRING_SIZE == 128, "update the string message");
static_assert(CONFIG_COMMAND_SIZE == 1024, "update the command message");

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
	}
	return "a valid value";
}

bool config_key_fail(
	const struct config_key *key, char *error, size_t error_size) {
	snprintf(error, error_size, "%s: expected %s", key->path,
		expected(key->type));
	return false;
}

static bool parse(const struct config_key *key, const char *value,
	size_t length, void *field) {
	switch (key->type) {
	case CONFIG_BOOL:
		return parse_bool(value, length, field);
	case CONFIG_COLOR:
		return parse_color(value, length, field);
	case CONFIG_STRING:
		return parse_text(value, length, field, CONFIG_STRING_SIZE);
	case CONFIG_COMMAND:
		return parse_command(value, length, field);
	}
	return false;
}

bool config_key_set(struct config *config, const struct config_key *key,
	const char *value, size_t length, char *error, size_t error_size) {
	char *field = (char *)config + key->offset;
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
	return config_key_set(
		config, found, value, strlen(value), error, error_size);
}

static void log_key(const struct config_key *key, const void *field) {
	switch (key->type) {
	case CONFIG_BOOL:
		log_debug("config %s=%s", key->path,
			*(const bool *)field ? "true" : "false");
		break;
	case CONFIG_COLOR: {
		const struct color *c = field;
		log_debug("config %s=#%02x%02x%02x%02x", key->path, c->red,
			c->green, c->blue, c->alpha);
		break;
	}
	case CONFIG_STRING:
	case CONFIG_COMMAND:
		log_debug("config %s=\"%s\"", key->path, (const char *)field);
		break;
	}
}

void config_log(const struct config *config) {
	for (size_t i = 0; i < key_count; i++) {
		log_key(&keys[i], (const char *)config + keys[i].offset);
	}
}
