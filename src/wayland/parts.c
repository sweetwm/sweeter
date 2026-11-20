#include <wayland-client.h>

#include "log.h"
#include "ui/ui.h"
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

// the card's place decides where its frost and shadows go
static void want_background(struct window *window, uint32_t scale) {
	const struct ui_content *content = window->ui->content;
	struct ui_rect card;
	if (!ui_place(content, UI_CARD, window->shown_width,
		    window->shown_height, scale, &card)) {
		return;
	}
	struct frost_card frost;
	ui_frost_card(&card, scale, &frost);
	backdrops_want(&window->backdrops, window->display, content->config,
		content->worker, scale_physical(scale, window->shown_width),
		scale_physical(scale, window->shown_height), scale, &frost);
}

// a new panel position takes effect with the window's next commit
static bool place(struct window *window) {
	uint32_t scale = window_scale(window);
	ui_set_scale(window->ui, scale);
	bool moved = false;
	for (int i = 0; i < UI_PARTS; i++) {
		struct panel *panel = window->panels[i];
		struct ui_rect rect;
		if (!panel) {
			continue;
		}
		if (!ui_place(window->ui->content, (enum ui_part)i,
			    window->shown_width, window->shown_height, scale,
			    &rect)) {
			panel_hide(panel);
		} else if (!panel_place(panel, &rect, scale, &moved)) {
			return false;
		}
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
	*ok = (window->ui || create_ui(window, content)) &&
	      (!window->relayout || place(window));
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
		log_error("dropping the UI until the next size or scale "
			  "change; the background stays");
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

// pointer coordinates on a part are its logical pixels
enum ui_hit window_hit(const struct window *window,
	const struct wl_surface *surface, double x, double y, size_t *item) {
	for (int i = 0; window->ui && i < UI_PARTS; i++) {
		const struct panel *panel = window->panels[i];
		if (panel && !panel->hidden && panel->surface == surface) {
			return ui_hit(window->ui->content, (enum ui_part)i,
				&panel->rect, x, y, item);
		}
	}
	return UI_HIT_NONE;
}
