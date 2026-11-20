#include "wayland/outputs.h"

#include <string.h>
#include <wayland-client.h>

#include "log.h"
#include "utf8.h"
#include "xdg-output-unstable-v1-client-protocol.h"

enum {
	// 4 brings the name
	OUTPUT_VERSION = 4,
	// 3 drops xdg_output.done for wl_output.done
	XDG_OUTPUT_MANAGER_VERSION = 3,
};

// the list moves on removal, so listeners find their entry by proxy
static struct output *by_wl(
	struct outputs *outputs, const struct wl_output *wl) {
	for (size_t i = 0; i < outputs->count; i++) {
		if (outputs->list[i].wl == wl) {
			return &outputs->list[i];
		}
	}
	return NULL;
}

static struct output *by_xdg(
	struct outputs *outputs, const struct zxdg_output_v1 *xdg) {
	for (size_t i = 0; i < outputs->count; i++) {
		if (outputs->list[i].xdg == xdg) {
			return &outputs->list[i];
		}
	}
	return NULL;
}

static void set_name(struct output *output, const char *name) {
	size_t length = utf8_line(
		name, strlen(name), output->name, sizeof output->name - 1);
	output->name[length] = '\0';
}

static void output_geometry(void *data, struct wl_output *wl, int32_t x,
	int32_t y, int32_t width, int32_t height, int32_t subpixel,
	const char *make, const char *model, int32_t transform) {
	(void)data;
	(void)wl;
	(void)x;
	(void)y;
	(void)width;
	(void)height;
	(void)subpixel;
	(void)make;
	(void)model;
	(void)transform;
}

static void output_mode(void *data, struct wl_output *wl, uint32_t flags,
	int32_t width, int32_t height, int32_t refresh) {
	(void)data;
	(void)wl;
	(void)flags;
	(void)width;
	(void)height;
	(void)refresh;
}

static void output_done(void *data, struct wl_output *wl) {
	struct outputs *outputs = data;
	struct output *output = by_wl(outputs, wl);
	if (output) {
		output->done = true;
	}
	outputs->generation++;
}

static void output_scale(void *data, struct wl_output *wl, int32_t factor) {
	(void)data;
	(void)wl;
	(void)factor;
}

static void output_name(void *data, struct wl_output *wl, const char *name) {
	struct output *output = by_wl(data, wl);
	if (output) {
		set_name(output, name);
	}
}

static void output_description(
	void *data, struct wl_output *wl, const char *description) {
	(void)data;
	(void)wl;
	(void)description;
}

static const struct wl_output_listener output_listener = {
	.geometry = output_geometry,
	.mode = output_mode,
	.done = output_done,
	.scale = output_scale,
	.name = output_name,
	.description = output_description,
};

static void xdg_position(
	void *data, struct zxdg_output_v1 *xdg, int32_t x, int32_t y) {
	struct outputs *outputs = data;
	struct output *output = by_xdg(outputs, xdg);
	if (output) {
		output->rect.x = x;
		output->rect.y = y;
		outputs->generation++;
	}
}

static void xdg_size(
	void *data, struct zxdg_output_v1 *xdg, int32_t width, int32_t height) {
	struct outputs *outputs = data;
	struct output *output = by_xdg(outputs, xdg);
	if (output) {
		output->rect.width = width;
		output->rect.height = height;
		outputs->generation++;
	}
}

static void xdg_done(void *data, struct zxdg_output_v1 *xdg) {
	(void)xdg;
	struct outputs *outputs = data;
	outputs->generation++;
}

// before wl_output v4 the name comes from here
static void xdg_name(void *data, struct zxdg_output_v1 *xdg, const char *name) {
	struct output *output = by_xdg(data, xdg);
	if (output && !output->name[0]) {
		set_name(output, name);
	}
}

static void xdg_description(
	void *data, struct zxdg_output_v1 *xdg, const char *description) {
	(void)data;
	(void)xdg;
	(void)description;
}

static const struct zxdg_output_v1_listener xdg_listener = {
	.logical_position = xdg_position,
	.logical_size = xdg_size,
	.done = xdg_done,
	.name = xdg_name,
	.description = xdg_description,
};

static void watch(struct outputs *outputs, struct output *output) {
	output->xdg = zxdg_output_manager_v1_get_xdg_output(
		outputs->manager, output->wl);
	if (!output->xdg) {
		log_warn("failed to follow an output's place");
		return;
	}
	zxdg_output_v1_add_listener(output->xdg, &xdg_listener, outputs);
}

void outputs_add(struct outputs *outputs, struct wl_registry *registry,
	uint32_t name, uint32_t version) {
	if (outputs->count == OUTPUTS_MAX) {
		log_warn("ignoring outputs past %d", OUTPUTS_MAX);
		return;
	}
	struct wl_output *wl =
		wl_registry_bind(registry, name, &wl_output_interface,
			version < OUTPUT_VERSION ? version : OUTPUT_VERSION);
	if (!wl) {
		log_error("failed to bind an output");
		return;
	}
	struct output *output = &outputs->list[outputs->count++];
	// done arrived with version 2
	*output = (struct output){
		.wl = wl,
		.global = name,
		.done = version < WL_OUTPUT_DONE_SINCE_VERSION,
	};
	wl_output_add_listener(wl, &output_listener, outputs);
	if (outputs->manager) {
		watch(outputs, output);
	}
}

void outputs_add_manager(struct outputs *outputs, struct wl_registry *registry,
	uint32_t name, uint32_t version) {
	outputs->manager = wl_registry_bind(registry, name,
		&zxdg_output_manager_v1_interface,
		version < XDG_OUTPUT_MANAGER_VERSION
			? version
			: XDG_OUTPUT_MANAGER_VERSION);
	for (size_t i = 0; outputs->manager && i < outputs->count; i++) {
		watch(outputs, &outputs->list[i]);
	}
}

static void destroy_output(struct output *output) {
	if (output->xdg) {
		zxdg_output_v1_destroy(output->xdg);
	}
	if (wl_output_get_version(output->wl) >=
		WL_OUTPUT_RELEASE_SINCE_VERSION) {
		wl_output_release(output->wl);
	} else {
		wl_output_destroy(output->wl);
	}
}

bool outputs_remove(struct outputs *outputs, uint32_t name) {
	for (size_t i = 0; i < outputs->count; i++) {
		if (outputs->list[i].global == name) {
			destroy_output(&outputs->list[i]);
			outputs->list[i] = outputs->list[--outputs->count];
			outputs->generation++;
			return true;
		}
	}
	return false;
}

void outputs_enter(
	struct outputs *outputs, const struct wl_output *wl, bool entered) {
	struct output *output = by_wl(outputs, wl);
	if (output) {
		output->entered = entered;
		outputs->generation++;
	}
}

static size_t entered(
	const struct outputs *outputs, struct ui_output on[OUTPUTS_MAX]) {
	size_t count = 0;
	for (size_t i = 0; i < outputs->count; i++) {
		const struct output *output = &outputs->list[i];
		if (output->entered) {
			on[count++] = (struct ui_output){
				.rect = output->rect, .name = output->name};
		}
	}
	return count;
}

const char *outputs_area(const struct outputs *outputs, const char *main,
	int32_t width, int32_t height, uint32_t scale, struct ui_rect *area) {
	struct ui_output on[OUTPUTS_MAX] = {0};
	size_t count = entered(outputs, on);
	size_t index = ui_area(on, count, main, outputs->lid_closed, width,
		height, scale, area);
	return index < count ? on[index].name : NULL;
}

bool outputs_settled(const struct outputs *outputs) {
	for (size_t i = 0; i < outputs->count; i++) {
		if (!outputs->list[i].done) {
			return false;
		}
	}
	return true;
}

bool outputs_set_lid(struct outputs *outputs, bool closed) {
	if (outputs->lid_closed == closed) {
		return false;
	}
	log_info("the lid is %s", closed ? "closed" : "open");
	outputs->lid_closed = closed;
	outputs->generation++;
	return true;
}

size_t outputs_tiles(const struct outputs *outputs, int32_t width,
	int32_t height, uint32_t scale, struct ui_rect tiles[OUTPUTS_MAX]) {
	struct ui_output on[OUTPUTS_MAX] = {0};
	size_t count = entered(outputs, on);
	return ui_tiles(on, count, width, height, scale, tiles);
}

void outputs_destroy(struct outputs *outputs) {
	for (size_t i = 0; i < outputs->count; i++) {
		destroy_output(&outputs->list[i]);
	}
	if (outputs->manager) {
		zxdg_output_manager_v1_destroy(outputs->manager);
	}
	*outputs = (struct outputs){0};
}
