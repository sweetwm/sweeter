#include <stdlib.h>

#include "app/app.h"
#include "log.h"
#include "ui/clock.h"
#include "ui/ui.h"
#include "wayland/scale.h"

// clipped to the part's box, as its own buffer would be
static bool draw_part(struct ui *ui, enum ui_part part, cairo_t *cr,
	int32_t width, int32_t height) {
	struct ui_rect rect;
	if (!ui_shows(ui->content, part) ||
		!ui_place(ui->content, part, width, height, ui->scale, &rect)) {
		return true;
	}
	cairo_save(cr);
	cairo_translate(cr, scale_physical(ui->scale, rect.x),
		scale_physical(ui->scale, rect.y));
	cairo_rectangle(cr, 0, 0, scale_physical(ui->scale, rect.width),
		scale_physical(ui->scale, rect.height));
	cairo_clip(cr);
	bool ok = ui_draw(ui, part, cr, &rect);
	cairo_restore(cr);
	return ok;
}

// the logical side a compositor would configure for this output
static int32_t logical(int32_t physical, uint32_t scale) {
	return (int32_t)(((int64_t)physical * SCALE_DENOMINATOR + scale / 2) /
			 scale);
}

static bool draw(cairo_t *cr, const struct ui_content *content,
	const struct preview *preview) {
	struct color base = content->config->background.color;
	cairo_set_source_rgb(
		cr, base.red / 255.0, base.green / 255.0, base.blue / 255.0);
	cairo_paint(cr);
	struct ui *ui = ui_create(content, preview->scale);
	if (!ui) {
		return false;
	}
	int32_t width = logical(preview->width, preview->scale);
	int32_t height = logical(preview->height, preview->scale);
	bool ok = true;
	for (int i = 0; ok && i < UI_PARTS; i++) {
		ok = draw_part(ui, (enum ui_part)i, cr, width, height);
	}
	ui_destroy(ui);
	return ok && cairo_status(cr) == CAIRO_STATUS_SUCCESS;
}

static int write_png(
	const struct ui_content *content, const struct preview *preview) {
	cairo_surface_t *surface = cairo_image_surface_create(
		CAIRO_FORMAT_ARGB32, preview->width, preview->height);
	cairo_t *cr = cairo_create(surface);
	bool drawn = draw(cr, content, preview);
	cairo_destroy(cr);
	cairo_status_t status =
		drawn ? cairo_surface_write_to_png(surface, preview->path)
		      : CAIRO_STATUS_SUCCESS;
	cairo_surface_destroy(surface);
	if (!drawn) {
		log_error("failed to draw the preview");
		return EXIT_FAILURE;
	}
	if (status != CAIRO_STATUS_SUCCESS) {
		log_error("failed to write the preview to %s: %s",
			preview->path, cairo_status_to_string(status));
		return EXIT_FAILURE;
	}
	log_info("wrote a %dx%d preview at scale %.3f to %s", preview->width,
		preview->height, scale_factor(preview->scale), preview->path);
	return EXIT_SUCCESS;
}

int app_preview(const struct config *config, const struct preview *preview) {
	struct clock clock = {.fd = -1};
	struct ui_content content = {.config = config};
	ui_content_start(&content, &clock);
	int status = write_png(&content, preview);
	clock_stop(&clock);
	return status;
}
