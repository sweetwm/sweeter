#ifndef SWEETGREET_POWER_UEVENT_H
#define SWEETGREET_POWER_UEVENT_H

#include <stdbool.h>
#include <stddef.h>

const char *uevent_find(
	const char *data, size_t length, const char *key, size_t *value_length);

// a kernel uevent message about a power supply
bool uevent_power_supply(const char *data, size_t length);

// the kernel's uevent stream, non-blocking, -1 and errno when it fails
int uevent_open(void);

enum uevent_result {
	UEVENT_QUIET,
	// a power supply changed, or messages were lost
	UEVENT_POWER,
	UEVENT_FAILED,
};

// reads every waiting message
enum uevent_result uevent_read(int fd);

#endif
