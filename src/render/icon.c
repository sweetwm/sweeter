#include "render/icon.h"

#include <math.h>

// as SVG strokes a viewBox, the line width scales with the icon
static void begin(cairo_t *cr, double x, double y, double size, double line) {
	cairo_save(cr);
	cairo_translate(cr, x - size / 2, y - size / 2);
	cairo_scale(cr, size / 24, size / 24);
	cairo_set_line_width(cr, line);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
	cairo_new_path(cr);
}

static void end(cairo_t *cr) {
	cairo_stroke(cr);
	cairo_restore(cr);
}

static void rounded(cairo_t *cr, double x, double y, double width,
	double height, double radius) {
	cairo_new_sub_path(cr);
	cairo_arc(cr, x + width - radius, y + radius, radius, -M_PI / 2, 0);
	cairo_arc(cr, x + width - radius, y + height - radius, radius, 0,
		M_PI / 2);
	cairo_arc(cr, x + radius, y + height - radius, radius, M_PI / 2, M_PI);
	cairo_arc(cr, x + radius, y + radius, radius, M_PI, 1.5 * M_PI);
	cairo_close_path(cr);
}

// <rect x="4" y="10" width="16" height="11" rx="3"/>
// <path d="M8 10V7a4 4 0 0 1 8 0v3"/>
void icon_lock(cairo_t *cr, double x, double y, double size) {
	begin(cr, x, y, size, 1.8);
	rounded(cr, 4, 10, 16, 11, 3);
	cairo_move_to(cr, 8, 10);
	cairo_line_to(cr, 8, 7);
	cairo_arc(cr, 12, 7, 4, M_PI, 2 * M_PI);
	cairo_line_to(cr, 16, 10);
	end(cr);
}

// <path d="M2 12s3.5-7 10-7 10 7 10 7-3.5 7-10 7S2 12 2 12z"/>
// <circle cx="12" cy="12" r="3"/>
void icon_eye(cairo_t *cr, double x, double y, double size, bool slashed) {
	begin(cr, x, y, size, 1.8);
	cairo_move_to(cr, 2, 12);
	cairo_curve_to(cr, 2, 12, 5.5, 5, 12, 5);
	cairo_curve_to(cr, 18.5, 5, 22, 12, 22, 12);
	cairo_curve_to(cr, 22, 12, 18.5, 19, 12, 19);
	cairo_curve_to(cr, 5.5, 19, 2, 12, 2, 12);
	cairo_close_path(cr);
	cairo_new_sub_path(cr);
	cairo_arc(cr, 12, 12, 3, 0, 2 * M_PI);
	if (slashed) {
		cairo_move_to(cr, 3, 3);
		cairo_line_to(cr, 21, 21);
	}
	end(cr);
}

// <path d="M5 12h14M13 6l6 6-6 6"/>
void icon_arrow(cairo_t *cr, double x, double y, double size) {
	begin(cr, x, y, size, 2.4);
	cairo_move_to(cr, 5, 12);
	cairo_line_to(cr, 19, 12);
	cairo_move_to(cr, 13, 6);
	cairo_line_to(cr, 19, 12);
	cairo_line_to(cr, 13, 18);
	end(cr);
}

// <path d="M12 4 4 13h5v7h6v-7h5z"/>
void icon_caps(cairo_t *cr, double x, double y, double size) {
	begin(cr, x, y, size, 2);
	cairo_move_to(cr, 12, 4);
	cairo_line_to(cr, 4, 13);
	cairo_line_to(cr, 9, 13);
	cairo_line_to(cr, 9, 20);
	cairo_line_to(cr, 15, 20);
	cairo_line_to(cr, 15, 13);
	cairo_line_to(cr, 20, 13);
	cairo_close_path(cr);
	end(cr);
}

// a circle head and half-ellipse shoulders in the same 24-unit box
void icon_person(cairo_t *cr, double x, double y, double size) {
	begin(cr, x, y, size, 1.8);
	cairo_arc(cr, 12, 8, 4, 0, 2 * M_PI);
	cairo_new_sub_path(cr);
	cairo_save(cr);
	cairo_translate(cr, 12, 21);
	cairo_scale(cr, 7, 6);
	cairo_arc(cr, 0, 0, 1, M_PI, 2 * M_PI);
	cairo_restore(cr);
	end(cr);
}

// <rect x="3" y="4" width="18" height="14" rx="2"/><path d="M3 8h18"/>
void icon_session(cairo_t *cr, double x, double y, double size) {
	begin(cr, x, y, size, 1.8);
	rounded(cr, 3, 4, 18, 14, 2);
	cairo_move_to(cr, 3, 8);
	cairo_line_to(cr, 21, 8);
	end(cr);
}

// <path d="m6 9 6 6 6-6"/>, turned over when up
void icon_chevron(cairo_t *cr, double x, double y, double size, bool up) {
	begin(cr, x, y, size, 1.8);
	double tip = up ? 9 : 15;
	double ends = up ? 15 : 9;
	cairo_move_to(cr, 6, ends);
	cairo_line_to(cr, 12, tip);
	cairo_line_to(cr, 18, ends);
	end(cr);
}

// <path d="M12 5v14M5 12h14"/>, stroke 2
void icon_plus(cairo_t *cr, double x, double y, double size) {
	begin(cr, x, y, size, 2);
	cairo_move_to(cr, 12, 5);
	cairo_line_to(cr, 12, 19);
	cairo_move_to(cr, 5, 12);
	cairo_line_to(cr, 19, 12);
	end(cr);
}
