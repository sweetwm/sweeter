#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <unistd.h>

#include "log.h"

static const char usage[] = "Usage: sweetgreet [options]\n"
			    "\n"
			    "  -h, --help     show this help\n"
			    "  -v, --version  show the version\n";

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
	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-h") == 0 ||
			strcmp(argv[i], "--help") == 0) {
			fputs(usage, stdout);
			return EXIT_SUCCESS;
		}
		if (strcmp(argv[i], "-v") == 0 ||
			strcmp(argv[i], "--version") == 0) {
			puts("sweetgreet " SWEETGREET_VERSION);
			return EXIT_SUCCESS;
		}
		fprintf(stderr, "sweetgreet: unknown option '%s'\n%s", argv[i],
			usage);
		return 2;
	}

	if (!log_level_ok) {
		log_warn("SWEETGREET_LOG is not error, warn, info or debug; "
			 "using info");
	}
	log_info("starting Sweetgreet version=%s", SWEETGREET_VERSION);
	return EXIT_SUCCESS;
}
