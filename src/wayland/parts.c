#include <wayland-client.h>

#include "config/config.h"
#include "log.h"
#include "power/lid.h"
#include "ui/ui.h"
#include "wayland/outputs.h"
#include "wayland/panel.h"
#include "wayland/scale.h"
#include "wayland/window.h"

void window_drop_ui(struct window *window) {
	for (int i = 0; i < UI_PARTS; i++) {
		panel_destroy(window->panels[i]);
		window->panels[i] = NULL;
	}
	ui_destroy(window->ui);
	window->ui = NULL;
}

static bool create_ui(struct window *window, const struct ui_content *content) {
	window->ui = ui_create(content, window_scale(window));
	if (!window->ui) {
		return false;
	}
	for (int i = 0; i < UI_PARTS; i++) {
		if (!ui_shows(content, (enum ui_part)i)) {
			continue;
		}
		window->panels[i] = panel_create(
			window->display, window->surface, (enum ui_part)i);
		if (!window->panels[i]) {
			return false;
		}
	}
	window->relayout = true;
	return true;
}

// parts are placed on the area, then moved onto the window with it
static bool place_part(
	const struct window *window, enum ui_part part, struct ui_rect *rect) {
	const struct ui_view *view = &window->view;
	if (!ui_place(window->ui->content, part, view->area.width,
		    view->area.height, view->step, rect)) {
		return false;
	}
	rect->x += view->area.x;
	rect->y += view->area.y;
	return true;
}

static bool same_view(const struct ui_view *a, const struct ui_view *b) {
	return a->area.x == b->area.x && a->area.y == b->area.y &&
	       a->area.width == b->area.width &&
	       a->area.height == b->area.height && a->zoom == b->zoom &&
	       a->scale == b->scale;
}

// one output of a window over several, such as cage's on two monitors
static void set_view(struct window *window, uint32_t scale) {
	struct ui_rect area;
	const char *output = outputs_area(window->outputs,
		window->ui->content->config->output.main, window->shown_width,
		window->shown_height, scale, &area);
	window->outputs_seen = window->outputs->generation;
	struct ui_view view;
	ui_zoom(window->ui->content, &area, scale, &view);
	if (same_view(&view, &window->view)) {
		return;
	}
	// zoom 0 is the first placement, where 1 is not worth a line
	if (view.zoom != window->view.zoom &&
		(window->view.zoom || view.zoom != SCALE_DENOMINATOR)) {
		log_info("the UI is zoomed %.3f", scale_factor(view.zoom));
	}
	window->view = view;
	if (output) {
		log_info("the UI is on output %s, %dx%d at %d,%d", output,
			area.width, area.height, area.x, area.y);
	} else if (window->area_on_output) {
		log_info("the UI is on the whole window, %dx%d", area.width,
			area.height);
	}
	window->area_on_output = output != NULL;
}

// the card's place decides where its frost and shadows go
static void want_background(struct window *window, uint32_t scale) {
	const struct ui_content *content = window->ui->content;
	struct ui_rect card;
	if (!place_part(window, UI_CARD, &card)) {
		return;
	}
	struct frost_card frost;
	ui_frost_card(&card, window->view.scale, &frost);
	struct ui_rect tiles[OUTPUTS_MAX];
	size_t count = outputs_tiles(window->outputs, window->shown_width,
		window->shown_height, scale, tiles);
	backdrops_want(&window->backdrops, window->display, content->config,
		content->worker, scale_physical(scale, window->shown_width),
		scale_physical(scale, window->shown_height), scale, tiles,
		count, &frost);
}

// a new panel position takes effect with the window's next commit
static bool place(struct window *window) {
	uint32_t scale = window_scale(window);
	set_view(window, scale);
	ui_set_scale(window->ui, window->view.scale);
	bool moved = false;
	for (int i = 0; i < UI_PARTS; i++) {
		struct panel *panel = window->panels[i];
		struct ui_rect rect;
		if (!panel) {
			continue;
		}
		if (!place_part(window, (enum ui_part)i, &rect)) {
			panel_hide(panel);
		} else if (!panel_place(panel, &rect, &window->view, &moved)) {
			return false;
		}
	}
	const struct ui_view *view = &window->view;
	int32_t lift = ui_menu_lift(window->ui->content, view->area.width,
		view->area.height, view->step);
	if (lift != window->ui->menu_lift) {
		window->ui->menu_lift = lift;
		window_mark_dirty(window, UI_MENU);
	}
	if (moved) {
		wl_surface_commit(window->surface);
	}
	window->relayout = false;
	want_background(window, scale);
	return true;
}

static bool render_parts(
	struct window *window, const struct ui_content *content, bool *ok) {
	*ok = window->ui || create_ui(window, content);
	if (window->outputs->generation != window->outputs_seen) {
		// an output that comes or goes may be a lid's doing
		outputs_set_lid(window->outputs, lid_closed());
		window->relayout = true;
	}
	if (window->relayout && window->view.area.width > 0 &&
		(window->outputs->count == 0 ||
			!outputs_settled(window->outputs))) {
		return false;
	}
	*ok = *ok && (!window->relayout || place(window));
	bool committed = false;
	for (int i = 0; *ok && i < UI_PARTS; i++) {
		if (!window->panels[i]) {
			continue;
		}
		enum panel_result result =
			panel_render(window->panels[i], window->ui);
		*ok = result != PANEL_FAILED;
		committed |= result == PANEL_COMMITTED;
	}
	return committed;
}

bool window_render_ui(struct window *window, const struct ui_content *content) {
	if (!(window->presented || window->scale_known) || !window->attached ||
		window->ui_failed || window->shown_width <= 0) {
		return false;
	}
	bool ok = true;
	bool committed = render_parts(window, content, &ok);
	if (!ok) {
		log_error("dropping the UI until the next minute, size or "
			  "scale change; the background stays");
		window_drop_ui(window);
		window->ui_failed = true;
	}
	return committed;
}

void window_mark_dirty(struct window *window, enum ui_part part) {
	if (window->panels[part]) {
		window->panels[part]->dirty = true;
	}
}

void window_relayout(struct window *window) {
	window->relayout = true;
}

void window_retry_ui(struct window *window) {
	window->ui_failed = false;
}

bool window_shows(const struct window *window, enum ui_part part) {
	const struct panel *panel = window->panels[part];
	return panel && !panel->hidden && panel->zoom;
}

// pointer coordinates on a part are its logical pixels, zoomed UI units
enum ui_hit window_hit(const struct window *window,
	const struct wl_surface *surface, double x, double y, size_t *item) {
	for (int i = 0; window->ui && i < UI_PARTS; i++) {
		const struct panel *panel = window->panels[i];
		if (window_shows(window, (enum ui_part)i) &&
			panel->surface == surface) {
			double zoom = scale_factor(panel->zoom);
			return ui_hit(window->ui->content, (enum ui_part)i,
				&panel->rect, x / zoom, y / zoom, item);
		}
	}
	return UI_HIT_NONE;
}
