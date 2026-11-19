#include <fcntl.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#include "app/app.h"
#include "config/args.h"
#include "config/config.h"
#include "log.h"

// a closed stdio number goes to the next socket we open, and the log with it
static bool stdio_open(void) {
	for (int fd = STDIN_FILENO; fd <= STDERR_FILENO; fd++) {
		if (fcntl(fd, F_GETFD) < 0 && open("/dev/null", O_RDWR) != fd) {
			return false;
		}
	}
	return true;
}

int main(int argc, char **argv) {
	struct timespec start = {0};
	clock_gettime(CLOCK_MONOTONIC, &start);
	if (!stdio_open()) {
		return EXIT_FAILURE;
	}
	bool log_level_ok = log_init();
	if (!app_protect()) {
		return EXIT_FAILURE;
	}
	struct args args;
	args_parse(&args, argc, argv);
	if (args.action == ARGS_HELP) {
		fputs(args_usage, stdout);
		return EXIT_SUCCESS;
	}
	if (args.action == ARGS_VERSION) {
		puts("sweetgreet " SWEETGREET_VERSION);
		return EXIT_SUCCESS;
	}

	// dates in the user's language; numbers and parsing stay in C
	setlocale(LC_TIME, "");
	if (!log_level_ok) {
		log_warn("SWEETGREET_LOG is not error, warn, info or debug; "
			 "using info");
	}
	log_info("starting Sweetgreet version=%s", SWEETGREET_VERSION);
	struct config config;
	char notice[CONFIG_NOTICE_SIZE];
	bool config_ok = args.ok;
	config_ok &=
		config_load(&config, args.config_path, args.no_config, notice);
	config_ok &=
		config_override(&config, args.overrides, args.override_count);
	config_log(&config);
	if (args.action == ARGS_CHECK) {
		return app_check(&config, config_ok) ? EXIT_SUCCESS
						     : EXIT_FAILURE;
	}
	if (args.action == ARGS_PREVIEW) {
		return app_preview(&config, notice, &args.preview);
	}
	return app_run(&config, notice, &start);
}
