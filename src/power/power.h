#ifndef SWEETGREET_POWER_POWER_H
#define SWEETGREET_POWER_POWER_H

#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>

#include "sessions/exec.h"

struct config;

enum power_action {
	POWER_SUSPEND,
	POWER_REBOOT,
	POWER_SHUTDOWN,
	POWER_ACTIONS,
};

// the buttons whose command was found, and what each one has running
struct power {
	enum power_action shown[POWER_ACTIONS];
	size_t count;
	struct command commands[POWER_ACTIONS];
	pid_t pids[POWER_ACTIONS];
	size_t armed;
	int timer_fd;
	enum power_action failed;
};

bool power_init(struct power *power);

// waits for nothing: a running command is reaped by init once we exit
void power_finish(struct power *power);

bool power_load(struct power *power, const struct config *config);

// "Suspend", "Reboot", "Shut down"
const char *power_label(enum power_action action);

bool power_press(struct power *power, size_t button);

// true when a button was armed
bool power_disarm(struct power *power);

// true when a failure showed, a key press clears it
bool power_dismiss(struct power *power);

// call when timer_fd is readable
void power_expire(struct power *power);

// after SIGCHLD; true when a command failed
bool power_reap(struct power *power);

#endif
