#include "power/uevent.h"

#include <string.h>

const char *uevent_find(const char *data, size_t length, const char *key,
	size_t *value_length) {
	size_t key_length = strlen(key);
	size_t at = 0;
	while (at < length) {
		size_t end = at;
		while (end < length && data[end] != '\n' && data[end] != '\0') {
			end++;
		}
		if (end - at > key_length && data[at + key_length] == '=' &&
			memcmp(data + at, key, key_length) == 0) {
			*value_length = end - at - key_length - 1;
			return data + at + key_length + 1;
		}
		at = end + 1;
	}
	return NULL;
}

bool uevent_power_supply(const char *data, size_t length) {
	static const char subsystem[] = "power_supply";
	size_t size = 0;
	const char *value = uevent_find(data, length, "SUBSYSTEM", &size);
	return value && size == sizeof subsystem - 1 &&
	       memcmp(value, subsystem, size) == 0;
}
