#include "power/lid.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>

#include "fs/file.h"

enum {
	LIDS_MAX = 4,
	LID_FILE_SIZE = 64,
};

static const char lid_dir[] = "/proc/acpi/button/lid";

static bool blank(char c) {
	return c == ' ' || c == '\t' || c == '\n';
}

static bool word(const char *data, size_t length, const char *expected) {
	size_t size = strlen(expected);
	if (length < size || memcmp(data, expected, size) != 0) {
		return false;
	}
	for (size_t i = size; i < length; i++) {
		if (!blank(data[i])) {
			return false;
		}
	}
	return true;
}

enum lid_state lid_parse(const char *data, size_t length) {
	static const char key[] = "state:";
	size_t at = sizeof key - 1;
	if (length < at || memcmp(data, key, at) != 0) {
		return LID_UNKNOWN;
	}
	while (at < length && blank(data[at])) {
		at++;
	}
	if (word(data + at, length - at, "open")) {
		return LID_OPEN;
	}
	return word(data + at, length - at, "closed") ? LID_CLOSED
						      : LID_UNKNOWN;
}

// a missing or unreadable lid counts as open
bool lid_closed(void) {
	DIR *dir = opendir(lid_dir);
	if (!dir) {
		return false;
	}
	bool closed = false;
	size_t seen = 0;
	for (struct dirent *entry = readdir(dir);
		entry && !closed && seen < LIDS_MAX; entry = readdir(dir)) {
		char path[sizeof lid_dir + sizeof entry->d_name + 8];
		char data[LID_FILE_SIZE];
		char error[8];
		size_t length = 0;
		if (entry->d_name[0] == '.') {
			continue;
		}
		seen++;
		snprintf(path, sizeof path, "%s/%s/state", lid_dir,
			entry->d_name);
		closed = file_read_small(path, data, sizeof data, &length,
				 error, sizeof error) == FILE_OK &&
			 lid_parse(data, length) == LID_CLOSED;
	}
	closedir(dir);
	return closed;
}
