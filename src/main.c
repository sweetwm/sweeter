#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/prctl.h>
#include <unistd.h>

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
	if (!stdio_open()) {
		return EXIT_FAILURE;
	}
	bool log_level_ok = log_init();
	// the secret must not be readable through ptrace or a core dump
	if (prctl(PR_SET_DUMPABLE, 0, 0, 0, 0) != 0) {
		log_error("cannot turn off core dumps: %m");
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

	if (!log_level_ok) {
		log_warn("SWEETGREET_LOG is not error, warn, info or debug; "
			 "using info");
	}
	log_info("starting Sweetgreet version=%s", SWEETGREET_VERSION);
	struct config config;
	bool config_ok = args.ok;
	config_ok &= config_load(&config, args.config_path, args.no_config);
	config_ok &=
		config_override(&config, args.overrides, args.override_count);
	config_log(&config);
	if (args.action == ARGS_CHECK) {
		if (!config_ok) {
			log_error("--check found problems");
			return EXIT_FAILURE;
		}
		log_info("--check found no problems");
	}
	return EXIT_SUCCESS;
}
