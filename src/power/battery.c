#include "power/battery.h"

#include <dirent.h>
#include <errno.h>
#include <linux/netlink.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "fs/file.h"
#include "log.h"
#include "netlink.h"
#include "power/uevent.h"

enum {
	// chargers and devices' batteries count too
	SUPPLIES_MAX = 16,
	SUPPLY_FILE_SIZE = 4096,
	// udev listens on group 2, group 1 is the kernel's own
	UEVENT_KERNEL_GROUP = 1,
};

// microwatt hours, far past any battery, so a sum times 100 fits
static const int64_t energy_max = 1000000000000000;

static bool is(const char *data, size_t length, const char *key,
	const char *expected) {
	size_t size = 0;
	const char *value = uevent_find(data, length, key, &size);
	return value && size == strlen(expected) &&
	       memcmp(value, expected, size) == 0;
}

// decimal digits only, from 0 to max
static bool number(const char *data, size_t length, const char *key,
	int64_t max, int64_t *out) {
	size_t size = 0;
	const char *value = uevent_find(data, length, key, &size);
	char digits[20];
	if (!value || size == 0 || size >= sizeof digits) {
		return false;
	}
	for (size_t i = 0; i < size; i++) {
		if (value[i] < '0' || value[i] > '9') {
			return false;
		}
	}
	memcpy(digits, value, size);
	digits[size] = '\0';
	char *end = NULL;
	errno = 0;
	long long parsed = strtoll(digits, &end, 10);
	if (errno != 0 || end != digits + size || parsed > max) {
		return false;
	}
	*out = parsed;
	return true;
}

// rounded; a battery may report more than full
static int32_t percent(int64_t now, int64_t full) {
	int64_t value = (now * 100 + full / 2) / full;
	return value < 100 ? (int32_t)value : 100;
}

void battery_add(struct battery_sum *sum, const char *data, size_t length) {
	if (is(data, length, "POWER_SUPPLY_TYPE", "Mains")) {
		sum->charging |= is(data, length, "POWER_SUPPLY_ONLINE", "1");
		return;
	}
	if (sum->count >= BATTERY_MAX ||
		!is(data, length, "POWER_SUPPLY_TYPE", "Battery") ||
		is(data, length, "POWER_SUPPLY_SCOPE", "Device") ||
		is(data, length, "POWER_SUPPLY_PRESENT", "0")) {
		return;
	}
	int64_t now = 0;
	int64_t full = 0;
	int64_t capacity = 0;
	bool energy = number(data, length, "POWER_SUPPLY_ENERGY_NOW",
			      energy_max, &now) &&
		      number(data, length, "POWER_SUPPLY_ENERGY_FULL",
			      energy_max, &full) &&
		      full > 0;
	if (!number(data, length, "POWER_SUPPLY_CAPACITY", 100, &capacity)) {
		if (!energy) {
			return;
		}
		capacity = percent(now, full);
	}
	sum->count++;
	sum->percents += (int32_t)capacity;
	if (energy) {
		sum->energy_now += now;
		sum->energy_full += full;
	} else {
		sum->energy_missing = true;
	}
	sum->charging |= is(data, length, "POWER_SUPPLY_STATUS", "Charging");
}

// by energy, so a small battery weighs less, else the average
struct battery battery_total(const struct battery_sum *sum) {
	struct battery battery = {0};
	// a charger alone shows nothing
	if (sum->count > 0) {
		battery.count = sum->count;
		battery.charging = sum->charging;
		int32_t count = (int32_t)sum->count;
		battery.percent =
			sum->energy_missing
				? (sum->percents + count / 2) / count
				: percent(sum->energy_now, sum->energy_full);
	}
	return battery;
}

bool battery_read(const char *root, struct battery *battery) {
	struct battery_sum sum = {0};
	DIR *dir = opendir(root);
	size_t seen = 0;
	for (struct dirent *entry = dir ? readdir(dir) : NULL;
		entry && seen < SUPPLIES_MAX; entry = readdir(dir)) {
		char path[512];
		char data[SUPPLY_FILE_SIZE];
		char error[8];
		size_t length = 0;
		if (entry->d_name[0] == '.') {
			continue;
		}
		seen++;
		int written = snprintf(
			path, sizeof path, "%s/%s/uevent", root, entry->d_name);
		if (written > 0 && (size_t)written < sizeof path &&
			file_read_small(path, data, sizeof data, &length, error,
				sizeof error) == FILE_OK) {
			battery_add(&sum, data, length);
		}
	}
	if (dir) {
		closedir(dir);
	}
	struct battery now = battery_total(&sum);
	bool changed = now.count != battery->count ||
		       now.percent != battery->percent ||
		       now.charging != battery->charging;
	*battery = now;
	return changed;
}

static void log_level(const struct battery *battery) {
	if (battery->count == 0) {
		log_info("no battery shows");
	} else {
		log_info("the battery is at %d%% and %s", (int)battery->percent,
			battery->charging ? "plugged in" : "discharging");
	}
}

void battery_watch(struct battery *battery, int *fd) {
	battery_read(BATTERY_ROOT, battery);
	if (battery->count == 0) {
		return;
	}
	log_level(battery);
	*fd = netlink_open(NETLINK_KOBJECT_UEVENT, UEVENT_KERNEL_GROUP);
	if (*fd < 0) {
		log_warn("failed to watch the power supplies: %m; the battery "
			 "updates once a minute");
	}
}

bool battery_update(struct battery *battery) {
	struct battery was = *battery;
	if (!battery_read(BATTERY_ROOT, battery)) {
		return false;
	}
	if (was.count != battery->count || was.charging != battery->charging) {
		log_level(battery);
	}
	return true;
}

bool battery_event(struct battery *battery, int *fd) {
	enum netlink_result result = netlink_read(*fd, uevent_power_supply);
	if (result == NETLINK_READ_FAILED) {
		log_warn("lost the power supply events: %m; the battery "
			 "updates once a minute");
		close(*fd);
		*fd = -1;
		return false;
	}
	return result == NETLINK_READ_CHANGED && battery_update(battery);
}
