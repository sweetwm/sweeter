#include "sessions/entry.h"

#include <string.h>

#include "sessions/exec.h"
#include "utf8.h"

enum key {
	KEY_NAME,
	KEY_EXEC,
	KEY_TRY_EXEC,
	KEY_DESKTOP_NAMES,
	KEY_HIDDEN,
	KEY_NO_DISPLAY,
	KEYS,
};

static const char *const key_names[KEYS] = {
	"Name", "Exec", "TryExec", "DesktopNames", "Hidden", "NoDisplay"};

// the string type's escapes; any other keeps its backslash, which Exec's
// own quoting and DesktopNames' \; still need
static bool unescape(const char *value, size_t length, char *out, size_t size,
	size_t *out_length) {
	static const char from[] = "sntr\\";
	static const char to[] = " \n\t\r\\";
	size_t used = 0;
	for (size_t i = 0; i < length; i++) {
		char c = value[i];
		const char *at = c == '\\' && i + 1 < length && value[i + 1]
					 ? strchr(from, value[i + 1])
					 : NULL;
		if (at) {
			c = to[at - from];
			i++;
		}
		if (used + 1 >= size) {
			return false;
		}
		out[used++] = c;
	}
	out[used] = '\0';
	*out_length = used;
	return true;
}

static bool set_text(const char *text, size_t length, char *out, size_t size) {
	if (length >= size || !utf8_is_plain(text, length)) {
		return false;
	}
	memcpy(out, text, length + 1);
	return true;
}

// a list split at ; (\; is a literal one), joined by :; an item that is not
// plain or holds a : is dropped, and one that does not fit ends the list
static void set_desktops(struct entry *e, const char *text, size_t length) {
	char item[ENTRY_TEXT_SIZE];
	size_t used = 0;
	size_t joined = 0;
	for (size_t i = 0; i <= length; i++) {
		if (i < length && text[i] == '\\' && i + 1 < length &&
			text[i + 1] == ';') {
			i++;
		} else if (i == length || text[i] == ';') {
			bool good = used > 0 && used < sizeof item &&
				    !memchr(item, ':', used) &&
				    utf8_is_plain(item, used);
			if (good && joined + (joined > 0) + used >=
					    sizeof e->desktops) {
				return;
			}
			if (good) {
				if (joined > 0) {
					e->desktops[joined++] = ':';
				}
				memcpy(e->desktops + joined, item, used);
				joined += used;
				e->desktops[joined] = '\0';
			}
			used = 0;
			continue;
		}
		if (used < sizeof item) {
			item[used] = text[i];
		}
		used++;
	}
}

static bool set(
	struct entry *e, enum key key, const char *value, size_t value_length) {
	char text[ENTRY_EXEC_SIZE];
	size_t length = 0;
	if (!unescape(value, value_length, text, sizeof text, &length)) {
		return false;
	}
	struct command command;
	size_t name_length = 0;
	switch (key) {
	case KEY_NAME:
		// a label like any outside text: cleaned, not refused
		name_length =
			utf8_line(text, length, e->name, sizeof e->name - 1);
		e->name[name_length] = '\0';
		return true;
	case KEY_EXEC:
		return exec_split(text, length, &command) &&
		       command.count > 0 &&
		       set_text(text, length, e->exec, sizeof e->exec);
	case KEY_TRY_EXEC:
		return set_text(text, length, e->try_exec, sizeof e->try_exec);
	case KEY_DESKTOP_NAMES:
		set_desktops(e, text, length);
		return true;
	case KEY_HIDDEN:
	case KEY_NO_DISPLAY:
		e->hidden |= length == 4 && memcmp(text, "true", 4) == 0;
		return true;
	case KEYS:
		break;
	}
	return false;
}

// Key = Value; other keys and localized ones such as Name[de] are not ours
static bool take(
	struct entry *e, bool seen[KEYS], const char *line, size_t length) {
	const char *equals = memchr(line, '=', length);
	if (!equals) {
		return true;
	}
	size_t key_length = (size_t)(equals - line);
	while (key_length > 0 && line[key_length - 1] == ' ') {
		key_length--;
	}
	const char *value = equals + 1;
	size_t value_length = length - (size_t)(value - line);
	while (value_length > 0 && *value == ' ') {
		value++;
		value_length--;
	}
	for (int k = 0; k < KEYS; k++) {
		if (strlen(key_names[k]) == key_length &&
			memcmp(key_names[k], line, key_length) == 0) {
			if (seen[k]) {
				return false;
			}
			seen[k] = true;
			return set(e, (enum key)k, value, value_length);
		}
	}
	return true;
}

bool entry_parse(const char *text, size_t length, struct entry *entry) {
	*entry = (struct entry){0};
	static const char group[] = "[Desktop Entry]";
	bool seen[KEYS] = {false};
	bool in_group = false;
	size_t at = 0;
	while (at < length) {
		const char *line = text + at;
		const char *newline = memchr(line, '\n', length - at);
		size_t n = newline ? (size_t)(newline - line) : length - at;
		at += n + 1;
		if (n > 0 && line[n - 1] == '\r') {
			n--;
		}
		if (n == 0 || line[0] == '#') {
			continue;
		}
		if (line[0] == '[') {
			if (in_group) {
				break;
			}
			in_group = n == sizeof group - 1 &&
				   memcmp(line, group, n) == 0;
			continue;
		}
		if (in_group && !take(entry, seen, line, n)) {
			*entry = (struct entry){0};
			return false;
		}
	}
	return seen[KEY_EXEC] && entry->name[0];
}
