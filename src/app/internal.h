#ifndef SWEETER_APP_INTERNAL_H
#define SWEETER_APP_INTERNAL_H

#include <stdbool.h>
#include <time.h>

#include "accounts/avatar.h"
#include "accounts/user.h"
#include "accounts/users.h"
#include "app/app.h"
#include "app/worker.h"
#include "greetd/conversation.h"
#include "input/input.h"
#include "net/wifi.h"
#include "power/battery.h"
#include "power/power.h"
#include "sessions/sessions.h"
#include "state/state.h"
#include "ui/clock.h"
#include "ui/field.h"
#include "ui/ui.h"
#include "wayland/display.h"
#include "wayland/window.h"

struct app {
	struct display display;
	struct window window;
	struct input input;
	struct conversation conversation;
	struct clock clock;
	struct field field;
	struct worker worker;
	struct user user;
	struct avatar avatar;
	struct sessions sessions;
	struct users users;
	struct state state;
	struct power power;
	struct battery battery;
	// the kernel's power supply events, -1 without a battery
	int uevent_fd;
	struct wifi wifi;
	// the kernel's network link events, -1 without Wi-Fi
	int link_fd;
	// the clock's minute whose tick last read the hardware
	time_t polled_minute;
	char hostname[APP_HOSTNAME_SIZE];
	struct ui_content content;
	const struct timespec *start;
	bool shown;
	bool ui_shown;
	bool background_shown;
	int signal_fd;
};

// the battery, Wi-Fi and idle suspend, after power_load
void hardware_start(struct app *app);

// once a minute: the lid, the battery and Wi-Fi
void hardware_poll(struct app *app);

// call when uevent_fd is readable
void hardware_uevent(struct app *app);

// call when link_fd is readable
void hardware_link(struct app *app);

// after the compositor's events and a reaped child
void hardware_idle(struct app *app);

void hardware_finish(struct app *app);

#endif
