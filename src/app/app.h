#ifndef SWEETGREET_APP_APP_H
#define SWEETGREET_APP_APP_H

#include <stdbool.h>
#include <time.h>

#include "config/args.h"
#include "config/config.h"

enum { APP_HOSTNAME_SIZE = 128 };

// the machine's name as plain text, empty when it has none
void app_hostname(char out[static APP_HOSTNAME_SIZE]);

// ignores SIGPIPE, blocks the signals the loop reads, and turns off ptrace
// and core dumps
bool app_protect(void);

// --check after the config: what a start would read without Wayland; true
// when config_ok and nothing else failed
bool app_check(const struct config *config, bool config_ok);

// draws the screen to a PNG through the same layout and drawing code,
// without Wayland or greetd; notice is config_load's
int app_preview(const struct config *config, const char *notice,
	const struct preview *preview);

// start is main's CLOCK_MONOTONIC time, for the timing log lines
int app_run(const struct config *config, const char *notice,
	const struct timespec *start);

#endif
