#ifndef SWEETGREET_CONFIG_INTERNAL_H
#define SWEETGREET_CONFIG_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>

#include "config/config.h"

// each type joins with its first key
enum config_type {
	CONFIG_BOOL,
	CONFIG_COLOR,
	CONFIG_STRING,
	// a string that splits as a desktop entry Exec line
	CONFIG_COMMAND,
	// empty or absolute
	CONFIG_PATH,
};

struct config_key {
	const char *path;
	enum config_type type;
	size_t offset;
};

// lengths, not strcmp, so a key with an escaped NUL never matches a name
const struct config_key *config_key_find(const char *path, size_t length);

// whether some key lives under the table at path
bool config_key_in_table(const char *path, size_t length);

bool config_key_fail(
	const struct config_key *key, char *error, size_t error_size);

bool config_key_set(struct config *config, const struct config_key *key,
	const char *value, size_t length, char *error, size_t error_size);

#endif
