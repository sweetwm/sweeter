#include "wayland/idle.h"

#include <wayland-client.h>

#include "ext-idle-notify-v1-client-protocol.h"
#include "log.h"

static void idled(void *data, struct ext_idle_notification_v1 *notification) {
	(void)notification;
	struct idle *idle = data;
	idle->idled = true;
}

static void resumed(void *data, struct ext_idle_notification_v1 *notification) {
	(void)notification;
	struct idle *idle = data;
	idle->idled = false;
}

static const struct ext_idle_notification_v1_listener listener = {
	.idled = idled,
	.resumed = resumed,
};

static void drop(struct idle *idle) {
	if (idle->notification) {
		ext_idle_notification_v1_destroy(idle->notification);
	}
	idle->notification = NULL;
	idle->seat = NULL;
	idle->idled = false;
}

void idle_watch(struct idle *idle, struct wl_seat *seat, uint32_t ms) {
	drop(idle);
	idle->ms = ms;
	if (!idle->notifier || !seat || ms == 0) {
		return;
	}
	idle->notification = ext_idle_notifier_v1_get_idle_notification(
		idle->notifier, ms, seat);
	if (!idle->notification) {
		log_warn("failed to watch for idle input");
		return;
	}
	ext_idle_notification_v1_add_listener(
		idle->notification, &listener, idle);
	idle->seat = seat;
}

void idle_finish(struct idle *idle) {
	drop(idle);
	if (idle->notifier) {
		ext_idle_notifier_v1_destroy(idle->notifier);
	}
	*idle = (struct idle){0};
}
