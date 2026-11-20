#ifndef SWEETGREET_POWER_LID_H
#define SWEETGREET_POWER_LID_H

#include <stdbool.h>
#include <stddef.h>

enum lid_state {
	LID_UNKNOWN,
	LID_OPEN,
	LID_CLOSED,
};

enum lid_state lid_parse(const char *data, size_t length);

bool lid_closed(void);

#endif
