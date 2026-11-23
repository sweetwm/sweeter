#include "app/app.h"

#include <errno.h>
#include <limits.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wayland-client.h>

#include "accounts/avatar.h"
#include "accounts/user.h"
#include "accounts/users.h"
#include "app/signals.h"
#include "app/worker.h"
#include "greetd/conversation.h"
#include "input/input.h"
#include "log.h"
#include "net/wifi.h"
#include "power/battery.h"
#include "power/lid.h"
#include "power/power.h"
#include "render/text.h"
#include "sessions/sessions.h"
#include "state/state.h"
#include "ui/clock.h"
#include "ui/field.h"
#include "ui/ui.h"
#include "utf8.h"
#include "wayland/display.h"
#include "wayland/window.h"

enum {
	FD_WAYLAND,
	FD_SIGNAL,
	FD_REPEAT,
	FD_GREETD,
	FD_CLOCK,
	FD_FIELD,
	FD_POWER,
	FD_WORKER,
	FD_UEVENT,
	FD_LINK,
	FD_COUNT,
};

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

static double elapsed_ms(const struct timespec *start) {
	struct timespec now = {0};
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (double)(now.tv_sec - start->tv_sec) * 1e3 +
	       (double)(now.tv_nsec - start->tv_nsec) / 1e6;
}

// what the card shows follows the login, the conversation and the keys
static void follow(struct app *app) {
	struct conversation *c = &app->conversation;
	if (c->refused) {
		c->refused = false;
		field_fail(&app->field);
		app->input.changed = true;
	}
	// the conversation's login is plain text, as the user lookup needs;
	// each login brings back its own last session
	if (strcmp(c->user, app->user.login) != 0) {
		user_lookup(&app->user, c->user, c->user_length);
		avatar_show(&app->avatar, app->user.login);
		sessions_remembered(
			&app->sessions, state_session(&app->state, c->user));
		app->input.changed = app->input.users_changed = true;
	}
	if (app->input.changed) {
		app->input.changed = false;
		window_mark_dirty(&app->window, UI_CARD);
	}
	if (app->input.users_changed) {
		app->input.users_changed = false;
		window_mark_dirty(&app->window, UI_USERS);
	}
	if (app->input.power_changed) {
		app->input.power_changed = false;
		window_mark_dirty(&app->window, UI_POWER);
	}
	if (app->input.layout_changed) {
		app->input.layout_changed = false;
		window_relayout(&app->window);
		window_mark_dirty(&app->window, UI_LAYOUT);
	}
	if (app->input.menu_changed) {
		app->input.menu_changed = false;
		window_relayout(&app->window);
		window_mark_dirty(&app->window, UI_MENU);
	}
}

// what the status pill holds sets its width, never the values shown
static unsigned status_items(const struct app *app) {
	return (app->battery.count > 0 ? 1U : 0U) |
	       (app->wifi.count > 0 ? 2U : 0U);
}

// a plug change swaps the timeout, so unplugging starts the count
static void watch_idle(struct app *app) {
	uint32_t ms = power_idle_ms(&app->power, &app->battery);
	if (ms == app->display.idle.ms) {
		return;
	}
	if (ms > 0) {
		log_info("suspend after %u min without input",
			(unsigned)(ms / 60000));
	} else {
		log_info("no suspend when idle");
	}
	display_idle(&app->display, ms);
}

static void show_status(struct app *app, unsigned items) {
	watch_idle(app);
	if (items != status_items(app)) {
		window_relayout(&app->window);
	}
	window_mark_dirty(&app->window, UI_STATUS);
}

// idle suspend reads the plug even with the pill off
static bool reads_battery(const struct app *app) {
	return app->content.config->status.battery ||
	       app->power.idle_battery_ms != app->power.idle_ac_ms;
}

// drawing from the loop makes a burst of events cost one frame; fonts, the
// worker and greetd come only once the first frame is out
static void render(struct app *app) {
	if (window_render(&app->window) && !app->shown) {
		wl_display_flush(app->display.wl);
		log_info("first frame in %.1f ms", elapsed_ms(app->start));
		app->shown = true;
		text_prepare();
		// without it the avatar shows initials
		worker_start(&app->worker);
		const struct config *config = app->content.config;
		users_load(&app->users, &config->accounts.hide);
		power_load(&app->power, config);
		if (reads_battery(app)) {
			battery_watch(&app->battery, &app->uevent_fd);
		}
		watch_idle(app);
		if (config->status.wifi) {
			wifi_watch(&app->wifi, &app->link_fd);
		}
		state_load(&app->state, config->state.dir);
		const char *login =
			users_initial(&app->users, config->accounts.list,
				app->state.user, config->accounts.default_user);
		conversation_switch(&app->conversation, login, strlen(login));
		conversation_connect(&app->conversation, getenv("GREETD_SOCK"));
		sessions_load(&app->sessions, getenv("XDG_DATA_DIRS"),
			config->session.command,
			config->session.default_session,
			config->session.console);
	}
	if (app->shown) {
		follow(app);
	}
	window_show_background(&app->window);
	app->content.frost = window_frost(&app->window);
	bool drawn = window_render_ui(&app->window, &app->content);
	// a corner the window could not place takes its focus with it
	if (input_place(&app->input, window_shows(&app->window, UI_USERS),
		    window_shows(&app->window, UI_POWER))) {
		follow(app);
		drawn |= window_render_ui(&app->window, &app->content);
	}
	if (drawn && !app->ui_shown) {
		log_info("first UI frame in %.1f ms", elapsed_ms(app->start));
		app->ui_shown = true;
	}
}

// a full socket waits for POLLOUT; false when the connection is gone
static bool flush(struct wl_display *wl, short *events) {
	*events = POLLIN;
	if (wl_display_flush(wl) < 0) {
		if (errno != EAGAIN) {
			return false;
		}
		*events |= POLLOUT;
	}
	return true;
}

// a retired background frees its job when collected, so next is read first
static void collect(struct app *app) {
	struct worker_job *next = NULL;
	for (struct worker_job *job = worker_collect(&app->worker); job;
		job = next) {
		next = job->next;
		bool ready = false;
		if (job == &app->avatar.job && avatar_collect(&app->avatar)) {
			window_mark_dirty(&app->window, UI_CARD);
		} else if (window_collect(&app->window, job, &ready) && ready &&
			   !app->background_shown) {
			log_info("background ready in %.1f ms",
				elapsed_ms(app->start));
			app->background_shown = true;
			// now, so the first key does not wait for it
			input_load_compose(&app->input);
		}
	}
}

// only a login the switcher's filter keeps is remembered, so a typo or a
// hidden user never is
static void remember(struct app *app) {
	const struct conversation *c = &app->conversation;
	const struct config *config = app->content.config;
	if (!users_passes(&app->users, c->user, &config->accounts.hide)) {
		return;
	}
	const struct session *session = sessions_chosen(&app->sessions);
	state_remember(&app->state, c->user, session ? session->id : "");
	state_save(&app->state, app->content.config->state.dir);
}

// the hardware is read once a minute, even when the clock shows seconds:
// a battery read is an EC query
static void tick(struct app *app) {
	if (clock_update(&app->clock)) {
		window_mark_dirty(&app->window, UI_CLOCK);
	}
	if (app->clock.minute == app->polled_minute) {
		return;
	}
	app->polled_minute = app->clock.minute;
	// nothing else tells us of a lid closed beside a monitor
	outputs_set_lid(&app->display.outputs, lid_closed());
	const struct config *config = app->content.config;
	unsigned items = status_items(app);
	bool battery = reads_battery(app) && battery_update(&app->battery);
	if ((config->status.wifi && wifi_update(&app->wifi)) || battery) {
		show_status(app, items);
	}
}

// reads what the compositor sent before it closed, such as a protocol error
static void read_last_error(struct wl_display *wl) {
	int error = errno;
	if (error != EPIPE) {
		wl_display_cancel_read(wl);
	} else if (wl_display_read_events(wl) == 0) {
		(void)wl_display_dispatch_pending(wl);
	}
	errno = error;
}

// false when a signal asks us to exit
static bool dispatch(struct app *app, const struct pollfd fds[FD_COUNT]) {
	bool child = false;
	if ((fds[FD_SIGNAL].revents & POLLIN) &&
		!signals_read(app->signal_fd, &child)) {
		return false;
	}
	// a failure shows on the status line
	if (child && power_reap(&app->power)) {
		app->input.changed = true;
	}
	// a wake that sends no input, such as a lid cage ignores, idles again
	if (app->power.suspend_ended) {
		app->power.suspend_ended = false;
		display_idle(&app->display, app->display.idle.ms);
	}
	if (app->display.idle.idled) {
		app->display.idle.idled = false;
		app->input.changed |= power_idle(&app->power);
	}
	if (fds[FD_REPEAT].revents & POLLIN) {
		input_repeat(&app->input);
	}
	if (fds[FD_CLOCK].revents & POLLIN) {
		tick(app);
	}
	if (fds[FD_FIELD].revents & POLLIN) {
		field_expire(&app->field);
		app->input.changed = true;
	}
	if (fds[FD_POWER].revents & POLLIN) {
		power_expire(&app->power);
		app->input.power_changed = true;
	}
	if (fds[FD_WORKER].revents & POLLIN) {
		collect(app);
	}
	if (fds[FD_UEVENT].revents) {
		unsigned items = status_items(app);
		if (battery_event(&app->battery, &app->uevent_fd)) {
			show_status(app, items);
		}
	}
	if (fds[FD_LINK].revents) {
		unsigned items = status_items(app);
		if (wifi_event(&app->wifi, &app->link_fd)) {
			show_status(app, items);
		}
	}
	if (fds[FD_GREETD].revents) {
		conversation_ready(&app->conversation, fds[FD_GREETD].revents);
		app->input.changed = true;
	}
	return true;
}

static int run(struct app *app) {
	struct wl_display *wl = app->display.wl;
	struct conversation *conversation = &app->conversation;
	struct pollfd fds[FD_COUNT] = {
		[FD_WAYLAND] = {.fd = wl_display_get_fd(wl)},
		[FD_SIGNAL] = {.fd = app->signal_fd, .events = POLLIN},
		[FD_REPEAT] = {.fd = app->input.repeat_fd, .events = POLLIN},
		[FD_CLOCK] = {.fd = app->clock.fd, .events = POLLIN},
		[FD_FIELD] = {.fd = app->field.timer_fd, .events = POLLIN},
		[FD_POWER] = {.fd = app->power.timer_fd, .events = POLLIN},
		[FD_WORKER] = {.events = POLLIN},
		[FD_UEVENT] = {.events = POLLIN},
		[FD_LINK] = {.events = POLLIN},
	};

	for (;;) {
		while (wl_display_prepare_read(wl) != 0) {
			if (wl_display_dispatch_pending(wl) < 0) {
				goto lost;
			}
		}
		render(app);
		// a negative fd is skipped, so a lost greetd stays out of poll
		fds[FD_GREETD].fd = conversation->socket.fd;
		fds[FD_WORKER].fd = app->worker.fd;
		fds[FD_UEVENT].fd = app->uevent_fd;
		fds[FD_LINK].fd = app->link_fd;
		fds[FD_GREETD].events = conversation_events(conversation);
		if (!flush(wl, &fds[FD_WAYLAND].events)) {
			read_last_error(wl);
			goto lost;
		}

		if (poll(fds, FD_COUNT, -1) < 0) {
			wl_display_cancel_read(wl);
			if (errno == EINTR) {
				continue;
			}
			log_error("poll failed: %m");
			return EXIT_FAILURE;
		}

		if (fds[FD_WAYLAND].revents & (POLLIN | POLLERR | POLLHUP)) {
			if (wl_display_read_events(wl) < 0) {
				goto lost;
			}
		} else {
			wl_display_cancel_read(wl);
		}
		if (wl_display_dispatch_pending(wl) < 0) {
			goto lost;
		}

		if (!dispatch(app, fds)) {
			return EXIT_SUCCESS;
		}
		// greetd starts the session once we are gone
		if (conversation->state == CONVERSATION_STARTED) {
			remember(app);
			return EXIT_SUCCESS;
		}
	}

lost:
	display_log_lost(&app->display);
	return EXIT_FAILURE;
}

void app_hostname(char out[static APP_HOSTNAME_SIZE]) {
	char name[HOST_NAME_MAX + 1] = "";
	if (gethostname(name, sizeof name) != 0) {
		log_warn("failed to read the hostname: %m");
	}
	// a name that filled the buffer may not be terminated
	name[HOST_NAME_MAX] = '\0';
	size_t length =
		utf8_line(name, strlen(name), out, APP_HOSTNAME_SIZE - 1);
	out[length] = '\0';
}

int app_run(const struct config *config, const char *notice,
	const struct timespec *start) {
	struct app app = {
		.input = {.repeat_fd = -1},
		.clock = {.fd = -1},
		.field = {.timer_fd = -1},
		.worker = {.fd = -1},
		.power = {.timer_fd = -1},
		.uevent_fd = -1,
		.link_fd = -1,
		.start = start,
		.signal_fd = -1,
	};
	app.content = (struct ui_content){
		.config = config,
		.input = &app.input,
		.conversation = &app.conversation,
		.field = &app.field,
		.user = &app.user,
		.avatar = &app.avatar,
		.sessions = &app.sessions,
		.users = &app.users,
		.power = &app.power,
		.battery = &app.battery,
		.wifi = &app.wifi,
		.hostname = app.hostname,
		.worker = &app.worker,
		.notice = notice,
	};
	conversation_init(&app.conversation,
		config->accounts.list ? config->accounts.default_user : "",
		&app.sessions);
	avatar_init(&app.avatar, config->accounts.avatar_dir, &app.worker);
	ui_content_start(&app.content, &app.clock);
	app_hostname(app.hostname);
	int status = EXIT_FAILURE;
	if (signals_open(&app.signal_fd) && field_init(&app.field) &&
		power_init(&app.power) &&
		input_init(&app.input, &app.conversation, &app.field,
			&app.sessions, &app.users, &app.power) &&
		display_connect(&app.display, &app.input) &&
		window_create(
			&app.window, &app.display, config->background.color)) {
		app.display.window = &app.window;
		status = run(&app);
	}
	// a running job finishes first; it owns the avatar pictures till then
	worker_stop(&app.worker);
	window_destroy(&app.window);
	display_disconnect(&app.display);
	avatar_finish(&app.avatar);
	input_finish(&app.input);
	field_finish(&app.field);
	power_finish(&app.power);
	conversation_finish(&app.conversation);
	clock_stop(&app.clock);
	if (app.signal_fd >= 0) {
		close(app.signal_fd);
	}
	if (app.uevent_fd >= 0) {
		close(app.uevent_fd);
	}
	if (app.link_fd >= 0) {
		close(app.link_fd);
	}
	return status;
}
