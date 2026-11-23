#include <stdint.h>
#include <unistd.h>

#include "app/internal.h"
#include "config/config.h"
#include "log.h"
#include "net/wifi.h"
#include "power/battery.h"
#include "power/lid.h"
#include "power/power.h"
#include "wayland/display.h"
#include "wayland/window.h"

// what the status pill holds sets its width, never the values shown
static unsigned status_items(const struct app *app) {
	return (app->battery.count > 0 ? 1U : 0U) |
	       (app->wifi.count > 0 ? 2U : 0U);
}

// a plug change swaps the timeout, so unplugging starts the count; without
// the notifier nothing idles, as the connect logged
static void watch_idle(struct app *app) {
	uint32_t ms = power_idle_ms(&app->power, &app->battery);
	if (!app->display.idle.notifier || ms == app->display.idle.ms) {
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

void hardware_start(struct app *app) {
	if (reads_battery(app)) {
		battery_watch(&app->battery, &app->uevent_fd);
	}
	watch_idle(app);
	if (app->content.config->status.wifi) {
		wifi_watch(&app->wifi, &app->link_fd);
	}
}

void hardware_poll(struct app *app) {
	// nothing else tells us of a lid closed beside a monitor
	outputs_set_lid(&app->display.outputs, lid_closed());
	unsigned items = status_items(app);
	bool battery = reads_battery(app) && battery_update(&app->battery);
	if ((app->content.config->status.wifi && wifi_update(&app->wifi)) ||
		battery) {
		show_status(app, items);
	}
}

void hardware_uevent(struct app *app) {
	unsigned items = status_items(app);
	if (battery_event(&app->battery, &app->uevent_fd)) {
		show_status(app, items);
	}
}

void hardware_link(struct app *app) {
	unsigned items = status_items(app);
	if (wifi_event(&app->wifi, &app->link_fd)) {
		show_status(app, items);
	}
}

void hardware_idle(struct app *app) {
	// a wake that sends no input, such as a lid cage ignores, idles again
	if (app->power.suspend_ended) {
		app->power.suspend_ended = false;
		display_idle(&app->display, app->display.idle.ms);
	}
	if (app->display.idle.idled) {
		app->display.idle.idled = false;
		app->input.changed |= power_idle(&app->power);
	}
}

void hardware_finish(struct app *app) {
	if (app->uevent_fd >= 0) {
		close(app->uevent_fd);
	}
	if (app->link_fd >= 0) {
		close(app->link_fd);
	}
	app->uevent_fd = app->link_fd = -1;
}
