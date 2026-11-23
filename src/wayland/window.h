#ifndef SWEETER_WAYLAND_WINDOW_H
#define SWEETER_WAYLAND_WINDOW_H

#include <stdbool.h>
#include <stdint.h>

#include "config/config.h"
#include "ui/ui.h"
#include "wayland/backdrop.h"
#include "wayland/display.h"

struct panel;
struct worker_job;

// the fullscreen toplevel, the background it shows and the UI parts on it
struct window {
	const struct display *display;
	// the display's, told which outputs the window is on
	struct outputs *outputs;
	struct wl_surface *surface;
	struct wp_viewport *viewport;
	struct wp_fractional_scale_v1 *fractional;
	struct xdg_surface *xdg_surface;
	struct xdg_toplevel *toplevel;
	struct wl_buffer *solid;
	// logical sizes, 0 where the compositor gave none
	int32_t width;
	int32_t height;
	int32_t bounds_width;
	int32_t bounds_height;
	int32_t shown_width;
	int32_t shown_height;
	uint32_t serial;
	bool configure_pending;
	bool attached;
	// in 120ths, 0 until the compositor sends one
	uint32_t fractional_scale;
	int32_t buffer_scale;
	// the UI waits for the compositor's scale, sent right after the first
	// commit, or else for the first frame's callback
	struct wl_callback *first_frame;
	bool presented;
	bool scale_known;
	struct ui *ui;
	struct panel *panels[UI_PARTS];
	// the size or scale changed since the panels were placed
	bool relayout;
	// the outputs' generation the panels were placed for
	uint32_t outputs_seen;
	// where the parts go and their size
	struct ui_view view;
	bool area_on_output;
	// a failed UI waits for a new size or scale
	bool ui_failed;
	struct backdrops backdrops;
};

// asks for fullscreen and commits with no buffer
bool window_create(
	struct window *window, struct display *display, struct color color);

// acks the latest configure and commits its size; true when it committed
bool window_render(struct window *window);

// creates, places and draws the UI once the first frame is shown; true when
// a part committed
bool window_render_ui(struct window *window, const struct ui_content *content);

// attaches a background that has become ready, and marks the card for its
// frost
void window_show_background(struct window *window);

// the frost under the card, NULL until a background with one is shown
const struct frost *window_frost(const struct window *window);

// a job the worker handed back; false when it is not the background's
bool window_collect(struct window *window, struct worker_job *job, bool *ready);

void window_mark_dirty(struct window *window, enum ui_part part);

// places the parts again before the next draw, as when the menu opens
void window_relayout(struct window *window);

// lets a UI dropped by a failed draw come back at the next draw
void window_retry_ui(struct window *window);

// the part is placed and mapped, or about to be
bool window_shows(const struct window *window, enum ui_part part);

// what a pointer at (x, y) on surface would press, and the menu row
enum ui_hit window_hit(const struct window *window,
	const struct wl_surface *surface, double x, double y, size_t *item);

// the scale in 120ths that the UI is drawn at
uint32_t window_scale(const struct window *window);

// the parts and the UI, as a failed draw or the teardown needs
void window_drop_ui(struct window *window);

void window_destroy(struct window *window);

#endif
