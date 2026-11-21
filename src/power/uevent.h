#ifndef SWEETER_POWER_UEVENT_H
#define SWEETER_POWER_UEVENT_H

#include <stdbool.h>
#include <stddef.h>

const char *uevent_find(
	const char *data, size_t length, const char *key, size_t *value_length);

// a kernel uevent message about a power supply
bool uevent_power_supply(const char *data, size_t length);

#endif
