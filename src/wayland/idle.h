#ifndef SWEETER_WAYLAND_IDLE_H
#define SWEETER_WAYLAND_IDLE_H

#include <stdbool.h>
#include <stdint.h>

struct ext_idle_notifier_v1;
struct ext_idle_notification_v1;
struct wl_seat;

// one notification on one seat, after ms without input on it
struct idle {
	// optional; nothing idles without it
	struct ext_idle_notifier_v1 *notifier;
	struct ext_idle_notification_v1 *notification;
	struct wl_seat *seat;
	uint32_t ms;
	// set by the compositor, cleared by the app that acts on it
	bool idled;
};

// the count starts over, even for the same seat and ms; 0 ms or no seat
// watches nothing
void idle_watch(struct idle *idle, struct wl_seat *seat, uint32_t ms);

void idle_finish(struct idle *idle);

#endif
