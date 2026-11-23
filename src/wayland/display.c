#include "wayland/display.h"

#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <wayland-client.h>

#include "cursor-shape-v1-client-protocol.h"
#include "ext-idle-notify-v1-client-protocol.h"
#include "fractional-scale-v1-client-protocol.h"
#include "log.h"
#include "viewporter-client-protocol.h"
#include "wayland/seat.h"
#include "xdg-output-unstable-v1-client-protocol.h"
#include "xdg-shell-client-protocol.h"

// highest versions whose requests and events this code handles
enum {
	// 6 brings wl_surface.preferred_buffer_scale, the integer scale
	COMPOSITOR_VERSION = 6,
	// 4 brings wl_surface.damage_buffer, which every surface uses
	COMPOSITOR_VERSION_MIN = 4,
	SUBCOMPOSITOR_VERSION = 1,
	SHM_VERSION = 1,
	// 4 brings configure_bounds, the size to take from a 0x0 configure
	WM_BASE_VERSION = 4,
	VIEWPORTER_VERSION = 1,
	FRACTIONAL_SCALE_VERSION = 1,
	CURSOR_SHAPE_VERSION = 1,
	// 2 adds only a notification that ignores inhibitors
	IDLE_NOTIFIER_VERSION = 1,
	// 7 maps the keymap MAP_PRIVATE
	SEAT_VERSION = 7,
};

static void *bind(struct wl_registry *registry, uint32_t name,
	const struct wl_interface *interface, uint32_t advertised,
	uint32_t supported) {
	return wl_registry_bind(registry, name, interface,
		advertised < supported ? advertised : supported);
}

static void wm_base_ping(
	void *data, struct xdg_wm_base *wm_base, uint32_t serial) {
	(void)data;
	xdg_wm_base_pong(wm_base, serial);
}

static const struct xdg_wm_base_listener wm_base_listener = {
	.ping = wm_base_ping,
};

static void add_seat(struct display *display, uint32_t name, uint32_t version) {
	struct wl_seat *wl = bind(display->registry, name, &wl_seat_interface,
		version, SEAT_VERSION);
	struct seat *seat = wl ? seat_create(display, wl, name) : NULL;
	if (!seat) {
		log_error("failed to bind a seat");
		return;
	}
	wl_list_insert(display->seats.prev, &seat->link);
	if (display->idle.ms > 0 && !display->idle.seat) {
		display_idle(display, display->idle.ms);
	}
}

static bool is(const char *interface, const struct wl_interface *wanted) {
	return strcmp(interface, wanted->name) == 0;
}

static void registry_global(void *data, struct wl_registry *registry,
	uint32_t name, const char *interface, uint32_t version) {
	struct display *display = data;

	// a second advertisement of a global we already hold is ignored
	if (!display->compositor && is(interface, &wl_compositor_interface)) {
		display->compositor = bind(registry, name,
			&wl_compositor_interface, version, COMPOSITOR_VERSION);
	} else if (!display->subcompositor &&
		   is(interface, &wl_subcompositor_interface)) {
		display->subcompositor =
			bind(registry, name, &wl_subcompositor_interface,
				version, SUBCOMPOSITOR_VERSION);
	} else if (!display->shm && is(interface, &wl_shm_interface)) {
		display->shm = bind(registry, name, &wl_shm_interface, version,
			SHM_VERSION);
	} else if (!display->wm_base && is(interface, &xdg_wm_base_interface)) {
		display->wm_base = bind(registry, name, &xdg_wm_base_interface,
			version, WM_BASE_VERSION);
		if (display->wm_base) {
			xdg_wm_base_add_listener(
				display->wm_base, &wm_base_listener, display);
		}
	} else if (!display->viewporter &&
		   is(interface, &wp_viewporter_interface)) {
		display->viewporter = bind(registry, name,
			&wp_viewporter_interface, version, VIEWPORTER_VERSION);
	} else if (!display->fractional_scale &&
		   is(interface, &wp_fractional_scale_manager_v1_interface)) {
		display->fractional_scale = bind(registry, name,
			&wp_fractional_scale_manager_v1_interface, version,
			FRACTIONAL_SCALE_VERSION);
	} else if (!display->cursor_shape &&
		   is(interface, &wp_cursor_shape_manager_v1_interface)) {
		display->cursor_shape = bind(registry, name,
			&wp_cursor_shape_manager_v1_interface, version,
			CURSOR_SHAPE_VERSION);
	} else if (!display->idle.notifier &&
		   is(interface, &ext_idle_notifier_v1_interface)) {
		display->idle.notifier =
			bind(registry, name, &ext_idle_notifier_v1_interface,
				version, IDLE_NOTIFIER_VERSION);
	} else if (!display->outputs.manager &&
		   is(interface, &zxdg_output_manager_v1_interface)) {
		outputs_add_manager(&display->outputs, registry, name, version);
	} else if (is(interface, &wl_output_interface)) {
		outputs_add(&display->outputs, registry, name, version);
	} else if (is(interface, &wl_seat_interface)) {
		add_seat(display, name, version);
	}
}

static void registry_global_remove(
	void *data, struct wl_registry *registry, uint32_t name) {
	(void)registry;
	struct display *display = data;
	if (outputs_remove(&display->outputs, name)) {
		return;
	}
	struct seat *seat = NULL;
	wl_list_for_each(seat, &display->seats, link) {
		if (seat->global == name) {
			wl_list_remove(&seat->link);
			// the notification goes before its seat
			if (display->idle.seat == seat->wl) {
				display_idle(display, display->idle.ms);
			}
			seat_destroy(seat);
			return;
		}
	}
}

static const struct wl_registry_listener registry_listener = {
	.global = registry_global,
	.global_remove = registry_global_remove,
};

static const char *missing_global(const struct display *display) {
	if (!display->compositor) {
		return wl_compositor_interface.name;
	}
	if (!display->subcompositor) {
		return wl_subcompositor_interface.name;
	}
	if (!display->shm) {
		return wl_shm_interface.name;
	}
	if (!display->wm_base) {
		return xdg_wm_base_interface.name;
	}
	if (!display->viewporter) {
		return wp_viewporter_interface.name;
	}
	return NULL;
}

bool display_connect(struct display *display, struct input *input) {
	*display = (struct display){.input = input};
	wl_list_init(&display->seats);
	display->wl = wl_display_connect(NULL);
	if (!display->wl) {
		log_error("failed to connect to Wayland: %m");
		return false;
	}

	display->registry = wl_display_get_registry(display->wl);
	if (!display->registry || wl_registry_add_listener(display->registry,
					  &registry_listener, display) != 0) {
		log_error("failed to create the Wayland registry");
		return false;
	}
	if (wl_display_roundtrip(display->wl) < 0) {
		display_log_lost(display);
		return false;
	}

	const char *missing = missing_global(display);
	if (missing) {
		log_error(
			"the compositor does not offer the required global %s",
			missing);
		return false;
	}
	uint32_t version = wl_compositor_get_version(display->compositor);
	if (version < COMPOSITOR_VERSION_MIN) {
		log_error("the compositor offers %s version %u; Sweeter needs "
			  "%d or later",
			wl_compositor_interface.name, version,
			COMPOSITOR_VERSION_MIN);
		return false;
	}
	if (!display->fractional_scale) {
		log_info("the compositor does not offer %s; using integer "
			 "scales",
			wp_fractional_scale_manager_v1_interface.name);
	}
	if (!display->cursor_shape) {
		log_info("the compositor does not offer %s; the cursor keeps "
			 "its shape",
			wp_cursor_shape_manager_v1_interface.name);
	}
	if (!display->outputs.manager) {
		log_info("the compositor does not offer %s; the UI uses the "
			 "whole window",
			zxdg_output_manager_v1_interface.name);
	}
	if (!display->idle.notifier) {
		log_info("the compositor does not offer %s; no suspend when "
			 "idle",
			ext_idle_notifier_v1_interface.name);
	}
	return true;
}

void display_idle(struct display *display, uint32_t ms) {
	struct seat *seat = NULL;
	if (!wl_list_empty(&display->seats)) {
		seat = wl_container_of(display->seats.next, seat, link);
	}
	idle_watch(&display->idle, seat ? seat->wl : NULL, ms);
}

void display_log_lost(struct display *display) {
	int error = wl_display_get_error(display->wl);
	if (error == EPROTO) {
		const struct wl_interface *interface = NULL;
		uint32_t id = 0;
		uint32_t code = wl_display_get_protocol_error(
			display->wl, &interface, &id);
		log_error("Wayland protocol error %u on %s@%u", code,
			interface ? interface->name : "unknown", id);
		return;
	}
	log_error(
		"Wayland connection lost: %s", strerror(error ? error : errno));
}

void display_disconnect(struct display *display) {
	if (!display->wl) {
		return;
	}
	idle_finish(&display->idle);
	struct seat *seat = NULL;
	struct seat *next = NULL;
	wl_list_for_each_safe(seat, next, &display->seats, link) {
		wl_list_remove(&seat->link);
		seat_destroy(seat);
	}
	outputs_destroy(&display->outputs);
	if (display->cursor_shape) {
		wp_cursor_shape_manager_v1_destroy(display->cursor_shape);
	}
	if (display->fractional_scale) {
		wp_fractional_scale_manager_v1_destroy(
			display->fractional_scale);
	}
	if (display->viewporter) {
		wp_viewporter_destroy(display->viewporter);
	}
	if (display->wm_base) {
		xdg_wm_base_destroy(display->wm_base);
	}
	if (display->shm) {
		wl_shm_destroy(display->shm);
	}
	if (display->subcompositor) {
		wl_subcompositor_destroy(display->subcompositor);
	}
	if (display->compositor) {
		wl_compositor_destroy(display->compositor);
	}
	if (display->registry) {
		wl_registry_destroy(display->registry);
	}
	wl_display_disconnect(display->wl);
	*display = (struct display){0};
}
