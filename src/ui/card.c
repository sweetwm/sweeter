#include <math.h>
#include <stdio.h>
#include <string.h>

#include "accounts/avatar.h"
#include "accounts/user.h"
#include "config/config.h"
#include "greetd/conversation.h"
#include "input/input.h"
#include "input/secret.h"
#include "log.h"
#include "render/icon.h"
#include "render/text.h"
#include "sessions/sessions.h"
#include "ui/field.h"
#include "ui/internal.h"
#include "ui/ui.h"
#include "wayland/scale.h"

// the eye shows while the field hides what is typed and takes keys
static bool shows_eye(const struct ui_content *content) {
	const struct conversation *c = content->conversation;
	return content->config->input.reveal_toggle &&
	       !conversation_visible(c) && !conversation_checking(c);
}

// a 135 degree gradient across a box, as the mockup's accent fills
static void accent_fill(
	const struct ui *ui, cairo_t *cr, double x, double y, double size) {
	const struct config *config = ui->content->config;
	cairo_pattern_t *gradient =
		cairo_pattern_create_linear(x, y, x + size, y + size);
	struct color a = config->theme.accent;
	struct color b = config->theme.accent2;
	cairo_pattern_add_color_stop_rgba(gradient, 0, a.red / 255.0,
		a.green / 255.0, a.blue / 255.0, a.alpha / 255.0);
	cairo_pattern_add_color_stop_rgba(gradient, 1, b.red / 255.0,
		b.green / 255.0, b.blue / 255.0, b.alpha / 255.0);
	cairo_pattern_set_dither(gradient, CAIRO_DITHER_DEFAULT);
	cairo_set_source(cr, gradient);
	cairo_fill(cr);
	cairo_pattern_destroy(gradient);
}

static void circle(cairo_t *cr, double x, double y, double radius) {
	cairo_new_sub_path(cr);
	cairo_arc(cr, x, y, radius, 0, 2 * M_PI);
}

// scaled once per scale and picture, so a key press only copies it
static cairo_surface_t *cut(cairo_surface_t *image, int32_t size) {
	cairo_surface_t *out =
		cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size, size);
	cairo_t *cr = cairo_create(out);
	circle(cr, size / 2.0, size / 2.0, size / 2.0);
	cairo_clip(cr);
	double factor = (double)size / cairo_image_surface_get_width(image);
	cairo_scale(cr, factor, factor);
	cairo_set_source_surface(cr, image, 0, 0);
	cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);
	cairo_paint(cr);
	cairo_status_t status = cairo_status(cr);
	cairo_destroy(cr);
	if (status != CAIRO_STATUS_SUCCESS) {
		log_error("failed to scale the avatar: %s",
			cairo_status_to_string(status));
		cairo_surface_destroy(out);
		return NULL;
	}
	return out;
}

const char *ui_initial(const char *name, char out[5]) {
	size_t length = 1;
	while (length < 4 && ((unsigned char)name[length] & 0xc0) == 0x80) {
		length++;
	}
	memcpy(out, name, length);
	out[length] = '\0';
	if (out[0] >= 'a' && out[0] <= 'z') {
		out[0] = (char)(out[0] - 'a' + 'A');
	}
	return out;
}

// the face: a picture, else initials, else a person while no login is known
static bool draw_face(struct ui *ui, cairo_t *cr, double x, double y,
	double radius, int32_t size) {
	const struct ui_content *content = ui->content;
	const struct config *config = content->config;
	const struct avatar *avatar = content->avatar;
	if (avatar->image) {
		if (ui->avatar && ui->avatar_generation != avatar->generation) {
			cairo_surface_destroy(ui->avatar);
			ui->avatar = NULL;
		}
		if (!ui->avatar) {
			ui->avatar = cut(avatar->image, size);
			ui->avatar_generation = avatar->generation;
		}
		if (!ui->avatar) {
			return false;
		}
		cairo_set_source_surface(
			cr, ui->avatar, round(x - radius), round(y - radius));
		cairo_paint(cr);
		return true;
	}
	// the mockup's lit disc is the accent at a fifth, fading to a
	// twentieth, over the panel
	cairo_pattern_t *shade = cairo_pattern_create_linear(
		x - radius, y - radius, x + radius, y + radius);
	struct color c = config->theme.accent;
	cairo_pattern_add_color_stop_rgba(
		shade, 0, c.red / 255.0, c.green / 255.0, c.blue / 255.0, 0.2);
	cairo_pattern_add_color_stop_rgba(
		shade, 1, c.red / 255.0, c.green / 255.0, c.blue / 255.0, 0.05);
	cairo_pattern_set_dither(shade, CAIRO_DITHER_DEFAULT);
	circle(cr, x, y, radius);
	cairo_set_source(cr, shade);
	cairo_fill(cr);
	cairo_pattern_destroy(shade);
	if (!content->user->login[0]) {
		ui_set_source(cr, config->theme.muted, 1);
		icon_person(cr, x, y, radius);
		return true;
	}
	char letter[5];
	text_set(ui->initials, ui_initial(content->user->name, letter));
	ui_set_source(cr, config->theme.text, 1);
	text_draw_centred(cr, ui->initials, 2 * x, y);
	return true;
}

// the accent ring, a panel-coloured gap, then the face
static bool draw_avatar(struct ui *ui, cairo_t *cr, int32_t width) {
	const struct config *config = ui->content->config;
	double s = scale_factor(ui->scale);
	double size = scale_physical(ui->scale, ui_theme.avatar_size);
	double x = width / 2.0;
	double y = size / 2;
	circle(cr, x, y, y);
	accent_fill(ui, cr, x - y, 0, size);
	double inner = y - ui_theme.avatar_ring * s;
	circle(cr, x, y, inner);
	struct color gap = config->theme.panel;
	gap.alpha = 0xff;
	ui_set_source(cr, gap, 1);
	cairo_fill(cr);
	double face = inner - ui_theme.avatar_border * s;
	return draw_face(ui, cr, x, y, face, (int32_t)round(2 * face));
}

static void draw_names(struct ui *ui, cairo_t *cr, int32_t width) {
	const struct ui_content *content = ui->content;
	const struct config *config = content->config;
	double s = scale_factor(ui->scale);
	const struct user *user = content->user;
	text_set(ui->name, user->login[0] ? user->name : "Other user");
	ui_set_source(cr, config->theme.text, 1);
	text_draw_centred(cr, ui->name, width, ui_theme.name_centre * s);
	if (user->login[0]) {
		char line[sizeof user->login + 1];
		snprintf(line, sizeof line, "@%s", user->login);
		text_set(ui->login, line);
		ui_set_source(cr, config->theme.dim, 1);
		text_draw_centred(
			cr, ui->login, width, ui_theme.login_centre * s);
	}
}

static const char *dots(struct ui *ui, const struct secret *secret) {
	size_t count = 0;
	for (size_t i = 0; i < secret->length && count < UI_DOTS_MAX; i++) {
		// a U+25CF dot per UTF-8 lead byte
		count += ((unsigned char)secret->bytes[i] & 0xc0) != 0x80;
	}
	for (size_t i = 0; i < count; i++) {
		memcpy(ui->dots + 3 * i, "\xe2\x97\x8f", 3);
	}
	ui->dots[3 * count] = '\0';
	return ui->dots;
}

static const char *placeholder(const struct conversation *c) {
	if (c->state == CONVERSATION_IDLE && c->user_length == 0) {
		return "Username";
	}
	if (c->state == CONVERSATION_PROMPTING && c->prompt_text[0]) {
		return c->prompt_text;
	}
	return "Password";
}

// what typed text shows goes in as plain text, never as markup
static PangoLayout *set_entry(struct ui *ui, enum field_state state,
	double width, struct color *color) {
	const struct ui_content *content = ui->content;
	const struct config *config = content->config;
	const struct input *input = content->input;
	PangoLayout *layout = ui->entry;
	const char *text = placeholder(content->conversation);
	*color = config->theme.dim;
	PangoEllipsizeMode mode = PANGO_ELLIPSIZE_END;
	switch (state) {
	case FIELD_IDLE:
	case FIELD_FAILED:
		break;
	case FIELD_TYPING:
		if (input->revealed ||
			conversation_visible(content->conversation)) {
			text = input->secret->bytes;
		} else {
			layout = ui->mask;
			text = dots(ui, input->secret);
		}
		*color = config->theme.text;
		// typing happens at the end, so the start gives way
		mode = PANGO_ELLIPSIZE_START;
		break;
	case FIELD_CHECKING:
		text = "Checking\xe2\x80\xa6";
		*color = config->theme.muted;
		break;
	}
	pango_layout_set_width(layout, (int)(width * PANGO_SCALE));
	pango_layout_set_ellipsize(layout, mode);
	text_set(layout, text);
	return layout;
}

static void draw_caret(const struct ui *ui, cairo_t *cr, double x, double y) {
	double s = scale_factor(ui->scale);
	double width = fmax(1, round(ui_theme.caret_width * s));
	double height = round(ui_theme.caret_height * s);
	ui_set_source(cr, ui->content->config->theme.accent, 1);
	cairo_rectangle(cr, round(x), round(y - height / 2), width, height);
	cairo_fill(cr);
}

static void draw_text(struct ui *ui, cairo_t *cr, const struct ui_field *f,
	enum field_state state) {
	double s = scale_factor(ui->scale);
	double left = f->text_left * s;
	double width = fmax(1, (f->text_right - f->text_left) * s);
	double y = f->centre_y * s;
	struct color color;
	PangoLayout *layout = set_entry(ui, state, width, &color);
	double caret = ui_theme.caret_gap * s;
	PangoRectangle logical;
	pango_layout_get_extents(layout, NULL, &logical);
	double end = left + logical.width / (double)PANGO_SCALE;
	// only the focused control shows a caret
	bool focused = ui->content->input->focus == INPUT_FOCUS_FIELD;
	ui_set_source(cr, color, 1);
	if (state == FIELD_TYPING) {
		text_draw(cr, layout, left, y);
		if (focused) {
			draw_caret(ui, cr, fmin(end, left + width) + caret, y);
		}
		return;
	}
	text_draw(cr, layout, left + 2 * caret, y);
	if (focused && state != FIELD_CHECKING) {
		draw_caret(ui, cr, left, y);
	}
}

// the pill, its accent ring and glow, then lock, text, eye and submit
static void draw_field(struct ui *ui, cairo_t *cr, const struct ui_rect *rect) {
	const struct ui_content *content = ui->content;
	const struct config *config = content->config;
	uint32_t scale = ui->scale;
	double s = scale_factor(scale);
	bool eye = shows_eye(content);
	struct ui_field f = ui_field_place(rect->width, eye);
	double left = scale_physical(scale, f.box.x);
	double top = scale_physical(scale, f.box.y);
	double right = scale_physical(scale, f.box.x + f.box.width);
	double bottom = scale_physical(scale, f.box.y + f.box.height);
	double radius = (bottom - top) / 2;
	enum field_state state =
		field_state(content->field, content->input->secret->length,
			conversation_checking(content->conversation));
	// Tab on the selector takes the ring, but never a failure's
	bool focused = content->input->focus == INPUT_FOCUS_FIELD ||
		       state == FIELD_FAILED;
	struct color ring = state == FIELD_FAILED ? config->theme.error
			    : focused		  ? config->theme.accent
						  : config->theme.border;
	if (focused) {
		ui_glow(cr, left, top, right, bottom, ui->scale, ring);
	}
	ui_rounded(cr, left, top, right, bottom, radius);
	ui_set_source(cr, config->theme.field, 1);
	cairo_fill(cr);
	// whole pixels, inset by half, so the line stays sharp
	double line = fmax(1, round(ui_theme.field_border * s));
	double in = line / 2;
	ui_rounded(
		cr, left + in, top + in, right - in, bottom - in, radius - in);
	ui_set_source(cr, ring, focused ? 0.55 : 1);
	cairo_set_line_width(cr, line);
	cairo_stroke(cr);

	double y = f.centre_y * s;
	double icon = ui_theme.icon_size * s;
	ui_set_source(cr, config->theme.muted, 1);
	icon_lock(cr,
		(f.box.x + ui_theme.field_pad_left + ui_theme.icon_size / 2.0) *
			s,
		y, icon);
	if (eye) {
		icon_eye(cr, f.eye_x * s, y, icon, content->input->revealed);
	}
	double submit = ui_theme.submit_size * s;
	circle(cr, f.submit_x * s, y, submit / 2);
	accent_fill(
		ui, cr, f.submit_x * s - submit / 2, y - submit / 2, submit);
	ui_set_source(cr, config->theme.field, 1);
	icon_arrow(cr, f.submit_x * s, y, ui_theme.arrow_size * s);
	draw_text(ui, cr, &f, state);
}

bool ui_draw_card(struct ui *ui, cairo_t *cr, const struct ui_rect *rect) {
	int32_t width = scale_physical(ui->scale, rect->width);
	if (!draw_avatar(ui, cr, width)) {
		return false;
	}
	draw_names(ui, cr, width);
	draw_field(ui, cr, rect);
	ui_draw_selector(ui, cr, rect);
	ui_draw_status(ui, cr, width);
	return true;
}

static bool inside(const struct ui_rect *r, double x, double y) {
	return x >= r->x && x < r->x + r->width && y >= r->y &&
	       y < r->y + r->height;
}

enum ui_hit ui_hit(const struct ui_content *content, enum ui_part part,
	const struct ui_rect *rect, double x, double y, size_t *item) {
	if (part == UI_MENU) {
		return ui_hit_menu(content, rect, x, y, item);
	}
	if (part == UI_USERS) {
		return ui_hit_users(content, rect, x, y, item);
	}
	if (part == UI_POWER) {
		return ui_hit_power(content, rect, x, y, item);
	}
	if (part != UI_CARD) {
		return UI_HIT_NONE;
	}
	struct ui_rect selector = ui_selector_place(rect->width);
	if (content->sessions->count > 0 && inside(&selector, x, y)) {
		return UI_HIT_SELECTOR;
	}
	bool eye = shows_eye(content);
	struct ui_field f = ui_field_place(rect->width, eye);
	if (y < f.box.y || y >= f.box.y + f.box.height) {
		return UI_HIT_NONE;
	}
	double half = ui_theme.submit_size / 2.0;
	if (fabs(x - f.submit_x) <= half && fabs(y - f.centre_y) <= half) {
		return UI_HIT_SUBMIT;
	}
	// the eye takes the room between the text and the button
	if (eye && x >= f.text_right && x < f.submit_x - half) {
		return UI_HIT_EYE;
	}
	return UI_HIT_NONE;
}
