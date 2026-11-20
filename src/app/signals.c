#include "app/signals.h"

#include <signal.h>
#include <sys/prctl.h>
#include <sys/signalfd.h>
#include <unistd.h>

#include "app/app.h"
#include "log.h"

// SIGCHLD reaps the power commands
static const int watched[] = {SIGHUP, SIGTERM, SIGINT, SIGCHLD};

enum { WATCHED_COUNT = sizeof watched / sizeof watched[0] };

static void signal_set(sigset_t *set) {
	sigemptyset(set);
	for (int i = 0; i < WATCHED_COUNT; i++) {
		sigaddset(set, watched[i]);
	}
}

bool app_protect(void) {
	// stderr may be a pipe whose reader is gone
	struct sigaction ignore = {.sa_handler = SIG_IGN};
	if (sigaction(SIGPIPE, &ignore, NULL) != 0) {
		log_error("failed to ignore SIGPIPE: %m");
		return false;
	}
	// blocked before any thread exists, so every thread inherits the mask
	sigset_t set;
	signal_set(&set);
	if (sigprocmask(SIG_BLOCK, &set, NULL) != 0) {
		log_error("failed to block signals: %m");
		return false;
	}
	// the secret must not be readable through ptrace or a core dump
	if (prctl(PR_SET_DUMPABLE, 0, 0, 0, 0) != 0) {
		log_error("failed to make the process undumpable: %m");
		return false;
	}
	return true;
}

bool signals_open(int *fd) {
	sigset_t set;
	signal_set(&set);
	*fd = signalfd(-1, &set, SFD_CLOEXEC | SFD_NONBLOCK);
	if (*fd < 0) {
		log_error("failed to monitor signals: %m");
		return false;
	}
	return true;
}

// SIGHUP only means the terminal that started us is gone
bool signals_read(int fd, bool *child) {
	bool running = true;
	struct signalfd_siginfo info;
	while (read(fd, &info, sizeof info) == (ssize_t)sizeof info) {
		if (info.ssi_signo == SIGCHLD) {
			*child = true;
		} else if (info.ssi_signo == SIGHUP) {
			log_info("received SIGHUP; ignoring it");
		} else {
			log_info("received %s; exiting",
				info.ssi_signo == SIGTERM ? "SIGTERM"
							  : "SIGINT");
			running = false;
		}
	}
	return running;
}
