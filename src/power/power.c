#include "power/power.h"

#include <errno.h>
#include <signal.h>
#include <spawn.h>
#include <string.h>
#include <sys/timerfd.h>
#include <sys/wait.h>
#include <unistd.h>

#include "config/config.h"
#include "fs/file.h"
#include "log.h"
#include "power/battery.h"

enum {
	POWER_CONFIRM_MS = 4000,
	MINUTE_MS = 60 * 1000,
};

extern char **environ;

static const char *const keys[POWER_ACTIONS] = {
	"power.suspend", "power.reboot", "power.shutdown"};

bool power_init(struct power *power) {
	*power = (struct power){.failed = POWER_ACTIONS};
	power->timer_fd =
		timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);
	if (power->timer_fd < 0) {
		log_error("failed to create the power confirm timer: %m");
		return false;
	}
	return true;
}

void power_finish(struct power *power) {
	if (power->timer_fd >= 0) {
		close(power->timer_fd);
	}
	*power = (struct power){.timer_fd = -1, .failed = POWER_ACTIONS};
}

const char *power_label(enum power_action action) {
	static const char *const labels[POWER_ACTIONS] = {
		"Suspend", "Reboot", "Shut down"};
	return action < POWER_ACTIONS ? labels[action] : "";
}

bool power_load(struct power *power, const struct config *config) {
	const char *const texts[POWER_ACTIONS] = {config->power.suspend,
		config->power.reboot, config->power.shutdown};
	power->count = 0;
	bool found = true;
	for (int i = 0; i < POWER_ACTIONS; i++) {
		struct command *command = &power->commands[i];
		// the config was checked by the same splitter
		if (!exec_split(texts[i], strlen(texts[i]), command) ||
			command->count == 0) {
			log_info("%s is empty; no %s button", keys[i],
				power_label((enum power_action)i));
		} else if (!file_program_found(command->argv[0])) {
			log_warn("%s: %s is not found; no %s button", keys[i],
				command->argv[0],
				power_label((enum power_action)i));
			found = false;
		} else {
			power->shown[power->count++] = (enum power_action)i;
		}
	}
	power->armed = power->count;
	bool suspends = power->count > 0 && power->shown[0] == POWER_SUSPEND;
	power->idle_battery_ms =
		suspends ? (uint32_t)config->power.idle_suspend_battery *
				   MINUTE_MS
			 : 0;
	power->idle_ac_ms =
		suspends ? (uint32_t)config->power.idle_suspend_ac * MINUTE_MS
			 : 0;
	return found;
}

// the child gets the signals we block and ignore back
static int spawn(const struct command *command, pid_t *pid) {
	posix_spawnattr_t attr;
	int error = posix_spawnattr_init(&attr);
	if (error != 0) {
		return error;
	}
	sigset_t none;
	sigset_t defaults;
	sigemptyset(&none);
	sigemptyset(&defaults);
	sigaddset(&defaults, SIGPIPE);
	error = posix_spawnattr_setsigmask(&attr, &none);
	if (error == 0) {
		error = posix_spawnattr_setsigdefault(&attr, &defaults);
	}
	if (error == 0) {
		error = posix_spawnattr_setflags(
			&attr, POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF);
	}
	if (error == 0) {
		error = posix_spawnp(pid, command->argv[0], NULL, &attr,
			(char *const *)command->argv, environ);
	}
	posix_spawnattr_destroy(&attr);
	return error;
}

// false when it could not start
static bool run(struct power *power, enum power_action action) {
	const struct command *command = &power->commands[action];
	if (power->pids[action] > 0) {
		log_info("%s is still running", keys[action]);
		return true;
	}
	int error = spawn(command, &power->pids[action]);
	if (error != 0) {
		power->pids[action] = 0;
		log_error("%s: failed to run %s: %s", keys[action],
			command->argv[0], strerror(error));
		return false;
	}
	log_info("%s: running %s", keys[action], command->argv[0]);
	return true;
}

static void arm(struct power *power, size_t button) {
	const struct itimerspec spec = {
		.it_value = {.tv_sec = POWER_CONFIRM_MS / 1000,
			.tv_nsec = (POWER_CONFIRM_MS % 1000) * 1000000L},
	};
	// without the timer the button stays armed until another press
	if (timerfd_settime(power->timer_fd, 0, &spec, NULL) != 0) {
		log_warn("failed to time the power confirm: %m");
	}
	power->armed = button;
}

bool power_disarm(struct power *power) {
	if (power->armed == power->count) {
		return false;
	}
	timerfd_settime(power->timer_fd, 0, &(struct itimerspec){0}, NULL);
	power->armed = power->count;
	return true;
}

bool power_press(struct power *power, size_t button) {
	if (button >= power->count) {
		return false;
	}
	enum power_action action = power->shown[button];
	power->failed = POWER_ACTIONS;
	if (action != POWER_SUSPEND && power->armed != button) {
		arm(power, button);
		return true;
	}
	power_disarm(power);
	if (!run(power, action)) {
		power->failed = action;
	}
	return true;
}

bool power_dismiss(struct power *power) {
	bool shown = power->failed != POWER_ACTIONS;
	power->failed = POWER_ACTIONS;
	return shown;
}

void power_expire(struct power *power) {
	uint64_t expirations = 0;
	if (read(power->timer_fd, &expirations, sizeof expirations) ==
		(ssize_t)sizeof expirations) {
		power->armed = power->count;
	}
}

bool power_reap(struct power *power) {
	bool failed = false;
	for (int i = 0; i < POWER_ACTIONS; i++) {
		int status = 0;
		pid_t pid = power->pids[i];
		pid_t done = pid > 0 ? waitpid(pid, &status, WNOHANG) : 0;
		if (done == 0 || (done < 0 && errno == EINTR)) {
			continue;
		}
		power->pids[i] = 0;
		power->suspend_ended |= i == POWER_SUSPEND;
		if (done < 0 ||
			(WIFEXITED(status) && WEXITSTATUS(status) == 0)) {
			continue;
		}
		if (WIFEXITED(status)) {
			log_warn("%s exited with status %d", keys[i],
				WEXITSTATUS(status));
		} else {
			log_warn("%s was killed by signal %d", keys[i],
				WTERMSIG(status));
		}
		power->failed = (enum power_action)i;
		failed = true;
	}
	return failed;
}

uint32_t power_idle_ms(
	const struct power *power, const struct battery *battery) {
	return battery->count > 0 && !battery->charging ? power->idle_battery_ms
							: power->idle_ac_ms;
}

bool power_idle(struct power *power) {
	if (power->count == 0 || power->shown[0] != POWER_SUSPEND) {
		return false;
	}
	log_info("no input for a while; suspending");
	if (run(power, POWER_SUSPEND)) {
		return false;
	}
	power->failed = POWER_SUSPEND;
	return true;
}
