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

// <path d="M20 14.5A8 8 0 1 1 9.5 4a6.5 6.5 0 0 0 10.5 10.5z"/>; SVG grows
// the second arc's radius until it reaches both ends
void icon_moon(cairo_t *cr, double x, double y, double size) {
	begin(cr, x, y, size, 1.9);
	cairo_arc(cr, 12.6435, 11.3565, 8, 0.40382, -1.97462);
	cairo_arc_negative(cr, 14.75, 9.25, 7.4246, -2.35619, 0.78540);
	cairo_close_path(cr);
	end(cr);
}

// <path d="M20 11a8 8 0 1 0-2.3 5.7M20 4v7h-7"/>
void icon_reboot(cairo_t *cr, double x, double y, double size) {
	begin(cr, x, y, size, 1.9);
	cairo_arc_negative(cr, 12.0005, 11.0862, 8, -0.01077, 0.77782);
	cairo_move_to(cr, 20, 4);
	cairo_line_to(cr, 20, 11);
	cairo_line_to(cr, 13, 11);
	end(cr);
}

// <path d="M12 3v9M6.3 6.3a8 8 0 1 0 11.4 0"/>
void icon_power(cairo_t *cr, double x, double y, double size) {
	begin(cr, x, y, size, 1.9);
	cairo_move_to(cr, 12, 3);
	cairo_line_to(cr, 12, 12);
	cairo_new_sub_path(cr);
	cairo_arc_negative(cr, 12, 11.9134, 8, -2.36385, -0.77774);
	end(cr);
}

// <rect x="3" y="4" width="18" height="12" rx="2"/><path d="M8 20h8M12 16v4"/>
void icon_monitor(cairo_t *cr, double x, double y, double size) {
	begin(cr, x, y, size, 1.8);
	rounded(cr, 3, 4, 18, 12, 2);
	cairo_move_to(cr, 8, 20);
	cairo_line_to(cr, 16, 20);
	cairo_move_to(cr, 12, 16);
	cairo_line_to(cr, 12, 20);
	end(cr);
}

// <rect x="2" y="6" width="20" height="12" rx="3"/>, a row of round-capped
// dots for keys and <path d="M8 14h8"/> for the space bar
void icon_keyboard(cairo_t *cr, double x, double y, double size) {
	begin(cr, x, y, size, 1.8);
	rounded(cr, 2, 6, 20, 12, 3);
	for (int i = 0; i < 4; i++) {
		cairo_move_to(cr, 6 + 4 * i, 10);
		cairo_line_to(cr, 6.01 + 4 * i, 10);
	}
	cairo_move_to(cr, 8, 14);
	cairo_line_to(cr, 16, 14);
	end(cr);
}

// <rect x="2" y="7" width="17" height="10" rx="2.5"/><path d="M22 11v2"/>
// <path d="M8.5 16a5 5 0 0 1 7 0M5 12.5a10 10 0 0 1 14 0M2 9a15 15 0 0 1 20
// 0"/> <circle cx="12" cy="19.5" r=".6"/>, its stroke filled in
void icon_wifi(cairo_t *cr, double x, double y, double size, int part) {
	static const double arcs[][3] = {
		{8.5, 16, 5}, {5, 12.5, 10}, {2, 9, 15}};
	begin(cr, x, y, size, 1.8);
	if (part <= 0) {
		cairo_arc(cr, 12, 19.5, 1.5, 0, 2 * M_PI);
		cairo_fill(cr);
		cairo_restore(cr);
		return;
	}
	// the chord from left to right, the centre below it
	const double *arc = arcs[part > 3 ? 2 : part - 1];
	double half = 12 - arc[0];
	double below = sqrt(arc[2] * arc[2] - half * half);
	double angle = atan2(-below, half);
	cairo_arc(cr, 12, arc[1] + below, arc[2], -M_PI - angle, angle);
	end(cr);
}

void icon_battery(cairo_t *cr, double x, double y, double size) {
	begin(cr, x, y, size, 1.8);
	rounded(cr, 2, 7, 17, 10, 2.5);
	cairo_move_to(cr, 22, 11);
	cairo_line_to(cr, 22, 13);
	end(cr);
}

// <rect x="4.5" y="9.5" width="10" height="5" rx="1"/>, 12 wide when full
// and never too thin to show its colour
void icon_battery_level(
	cairo_t *cr, double x, double y, double size, double level) {
	if (level <= 0) {
		return;
	}
	begin(cr, x, y, size, 0);
	rounded(cr, 4.5, 9.5, fmax(12 * fmin(level, 1), 2), 5, 1);
	cairo_fill(cr);
	cairo_restore(cr);
}

// filled, centred in the battery's body and clear of its outline
void icon_bolt(cairo_t *cr, double x, double y, double size) {
	begin(cr, x, y, size, 0);
	cairo_move_to(cr, 12.4, 8.4);
	cairo_line_to(cr, 7, 12.9);
	cairo_line_to(cr, 10.5, 12.9);
	cairo_line_to(cr, 8.6, 15.6);
	cairo_line_to(cr, 14, 11.1);
	cairo_line_to(cr, 10.5, 11.1);
	cairo_close_path(cr);
	cairo_fill(cr);
	cairo_restore(cr);
}
