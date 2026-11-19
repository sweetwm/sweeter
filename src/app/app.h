#ifndef SWEETGREET_APP_APP_H
#define SWEETGREET_APP_APP_H

#include <stdbool.h>
#include <time.h>

#include "config/config.h"

// ignores SIGPIPE, blocks the signals the loop reads, and turns off ptrace
// and core dumps
bool app_protect(void);

// --check after the config: what a start would read without Wayland; true
// when config_ok and nothing else failed
bool app_check(const struct config *config, bool config_ok);

// start is main's CLOCK_MONOTONIC time, for the timing log lines
int app_run(const struct config *config, const struct timespec *start);

#endif
