#ifndef SWEETER_WAYLAND_PANEL_H
#define SWEETER_WAYLAND_PANEL_H

#include <stdbool.h>
#include <stdint.h>

#include "ui/ui.h"

struct buffer;
struct display;
struct wl_surface;

enum { PANEL_BUFFERS = 2 };

enum panel_result {
	PANEL_IDLE,
	PANEL_COMMITTED,
	PANEL_FAILED,
};

// one part of the UI as a desynchronized subsurface of the window
struct panel {
	const struct display *display;
	enum ui_part part;
	struct wl_surface *surface;
	struct wl_subsurface *subsurface;
	struct wp_viewport *viewport;
	struct wl_callback *frame;
	struct buffer *buffers[PANEL_BUFFERS];
	int next_buffer;
	// UI units on the window; the view's zoom makes them logical pixels
	struct ui_rect rect;
	uint32_t scale;
	uint32_t zoom;
	bool dirty;
	// the part has no room; it unmaps until placed again
	bool hidden;
	bool mapped;
};

struct panel *panel_create(const struct display *display,
	struct wl_surface *parent, enum ui_part part);

// moved is set when the parent must commit for the new position
bool panel_place(struct panel *panel, const struct ui_rect *rect,
	const struct ui_view *view, bool *moved);

void panel_hide(struct panel *panel);

// draws and commits when dirty, with no frame pending and a free buffer
enum panel_result panel_render(struct panel *panel, struct ui *ui);

// the frame callback, subsurface, viewport and surface go before the buffers
void panel_destroy(struct panel *panel);

#endif
