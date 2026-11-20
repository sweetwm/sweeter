#ifndef SWEETGREET_POWER_BATTERY_H
#define SWEETGREET_POWER_BATTERY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BATTERY_ROOT "/sys/class/power_supply"

enum { BATTERY_MAX = 8 };

// what the status pill shows
struct battery {
	// the system's batteries, none hides the pill
	size_t count;
	int32_t percent;
	// on mains power, or a battery says it is charging
	bool charging;
};

// the power supplies added so far
struct battery_sum {
	size_t count;
	int64_t energy_now;
	int64_t energy_full;
	// one battery without energy figures makes the total an average
	bool energy_missing;
	int32_t percents;
	bool charging;
};

void battery_add(struct battery_sum *sum, const char *data, size_t length);

struct battery battery_total(const struct battery_sum *sum);

bool battery_read(const char *root, struct battery *battery);

void battery_watch(struct battery *battery, int *fd);

// on the minute tick, for a level no event reports; true when it changed
bool battery_update(struct battery *battery);

// call when *fd is readable; a failed socket is closed and set to -1
bool battery_event(struct battery *battery, int *fd);

#endif
