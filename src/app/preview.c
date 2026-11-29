#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "accounts/avatar.h"
#include "accounts/user.h"
#include "accounts/users.h"
#include "app/app.h"
#include "background/frost.h"
#include "background/job.h"
#include "greetd/conversation.h"
#include "input/input.h"
#include "input/secret.h"
#include "log.h"
#include "net/wifi.h"
#include "power/battery.h"
#include "power/power.h"
#include "sessions/sessions.h"
#include "ui/clock.h"
#include "ui/field.h"
#include "ui/ui.h"
#include "wayland/scale.h"

// the logical side a compositor would configure for this output
static int32_t logical(int32_t physical, uint32_t scale) {
	return (int32_t)(((int64_t)physical * SCALE_DENOMINATOR + scale / 2) /
			 scale);
}

// the whole window, as on one output
static void view_of(const struct ui_content *content,
	const struct preview *preview, struct ui_view *view) {
	struct ui_rect area = {0, 0, logical(preview->width, preview->scale),
		logical(preview->height, preview->scale)};
	ui_zoom(content, &area, preview->scale, view);
}

// clipped to the part's box, as its own buffer would be
static bool draw_part(struct ui *ui, enum ui_part part, cairo_t *cr,
	const struct ui_view *view) {
	struct ui_rect rect;
	if (!ui_shows(ui->content, part) ||
		!ui_place(ui->content, part, view->area.width,
			view->area.height, view->step, &rect)) {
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

// the background as the worker would draw it, NULL with the base colour
static cairo_surface_t *paint_background(const struct ui_content *content,
	const struct preview *preview, struct frost *frost) {
	struct ui_view view;
	view_of(content, preview, &view);
	struct ui_rect card;
	struct frost_card spec;
	if (!ui_place(content, UI_CARD, view.area.width, view.area.height,
		    view.step, &card)) {
		return NULL;
	}
	ui_frost_card(&card, view.scale, &spec);
	cairo_surface_t *surface = cairo_image_surface_create(
		CAIRO_FORMAT_RGB24, preview->width, preview->height);
	char error[256] = "out of memory";
	if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS ||
		!background_paint(content->config, preview->scale, &spec,
			surface, frost, error, sizeof error)) {
		log_warn("background: %s; keeping the base colour", error);
		cairo_surface_destroy(surface);
		return NULL;
	}
	return surface;
}

static bool draw(cairo_t *cr, const struct ui_content *content,
	cairo_surface_t *background, const struct preview *preview) {
	struct color base = content->config->background.color;
	cairo_set_source_rgb(
		cr, base.red / 255.0, base.green / 255.0, base.blue / 255.0);
	cairo_paint(cr);
	if (background) {
		cairo_set_source_surface(cr, background, 0, 0);
		cairo_paint(cr);
	}
	struct ui_view view;
	view_of(content, preview, &view);
	struct ui *ui = ui_create(content, view.scale);
	if (!ui) {
		return false;
	}
	ui->menu_lift = ui_menu_lift(
		content, view.area.width, view.area.height, view.step);
	bool ok = true;
	for (int i = 0; ok && i < UI_PARTS; i++) {
		ok = draw_part(ui, (enum ui_part)i, cr, &view);
	}
	ui_destroy(ui);
	return ok && cairo_status(cr) == CAIRO_STATUS_SUCCESS;
}

static int write_png(const struct ui_content *content,
	cairo_surface_t *background, const struct preview *preview) {
	cairo_surface_t *surface = cairo_image_surface_create(
		CAIRO_FORMAT_ARGB32, preview->width, preview->height);
	cairo_t *cr = cairo_create(surface);
	bool drawn = draw(cr, content, background, preview);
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

// sample texts as the conversation, pam_faillock and pam_fprintd word them
static void converse(struct conversation *c, enum preview_state state) {
	static const char info[] =
		"Place your finger on the fingerprint reader";
	static const char refused[] = "Wrong password";
	static const char locked[] =
		"The account is locked due to 3 failed logins. (10 minutes "
		"left to unlock) Login failed";
	bool login = c->user_length == 0;
	c->state = login ? CONVERSATION_IDLE : CONVERSATION_PROMPTING;
	c->prompt = GREETD_PROMPT_SECRET;
	snprintf(c->prompt_text, sizeof c->prompt_text, "Password");
	switch (state) {
	case PREVIEW_VISIBLE:
		c->prompt = GREETD_PROMPT_VISIBLE;
		snprintf(c->prompt_text, sizeof c->prompt_text, "7 + 2");
		break;
	case PREVIEW_CHECKING:
		c->state = CONVERSATION_ANSWERING;
		break;
	case PREVIEW_INFO:
		snprintf(c->note, sizeof c->note, "%s", info);
		break;
	case PREVIEW_FAILED:
	case PREVIEW_ERROR:
		snprintf(c->note, sizeof c->note, "%s",
			state == PREVIEW_ERROR ? locked : refused);
		c->note_error = true;
		break;
	case PREVIEW_OFFLINE:
		c->offline = "Not connected to greetd";
		break;
	case PREVIEW_IDLE:
	case PREVIEW_TYPING:
	case PREVIEW_REVEALED:
	case PREVIEW_CAPS:
	case PREVIEW_MENU:
	case PREVIEW_USERS:
	case PREVIEW_POWER:
	case PREVIEW_CONFIRM:
	case PREVIEW_STATES:
		break;
	}
}

// the samples given, else the machine's own battery and Wi-Fi
static void status_sample(const struct config *config,
	const struct preview *preview, struct battery *battery,
	struct wifi *wifi) {
	*battery = (struct battery){0};
	*wifi = (struct wifi){0};
	if (preview->battery >= 0) {
		*battery = (struct battery){
			1, preview->battery, preview->charging};
	} else if (preview->battery == PREVIEW_STATUS_OWN &&
		   config->status.battery) {
		battery_read(BATTERY_ROOT, battery);
	}
	if (preview->wifi >= 0) {
		*wifi = (struct wifi){1, preview->wifi};
	} else if (preview->wifi == PREVIEW_STATUS_OWN && config->status.wifi) {
		wifi_read(WIFI_NET_ROOT, WIFI_PROC, wifi);
	}
}

static const char *sample(enum preview_state state) {
	switch (state) {
	case PREVIEW_TYPING:
	case PREVIEW_REVEALED:
		return "sweeter";
	case PREVIEW_VISIBLE:
		return "9";
	default:
		return "";
	}
}

int app_preview(const struct config *config, const char *notice,
	const struct preview *preview) {
	enum preview_state state = preview->state;
	struct secret *secret = secret_create();
	if (!secret) {
		return EXIT_FAILURE;
	}
	secret_append(secret, sample(state), strlen(sample(state)));
	// as greetd's environment would give them, so the menu is the real one
	struct sessions sessions;
	if (preview->session_count > 0) {
		sessions_sample(&sessions, preview->session_names,
			preview->session_count, config->session.default_session,
			config->session.console);
	} else {
		sessions_load(&sessions, getenv("XDG_DATA_DIRS"),
			config->session.command,
			config->session.default_session,
			config->session.console);
	}
	// the machine's own users, as no state is read
	struct users users;
	users_load(&users, &config->accounts.hide);
	// the buttons a start would show
	struct power power = {.timer_fd = -1, .failed = POWER_ACTIONS};
	power_load(&power, config);
	char hostname[APP_HOSTNAME_SIZE];
	app_hostname(hostname);
	bool menu = state == PREVIEW_MENU;
	bool switcher = state == PREVIEW_USERS;
	bool buttons = state == PREVIEW_POWER;
	struct battery battery;
	struct wifi wifi;
	status_sample(config, preview, &battery, &wifi);
	// the last button, shut down by default
	if (state == PREVIEW_CONFIRM && power.count > 0) {
		power.armed = power.count - 1;
	}
	struct conversation conversation;
	conversation_init(&conversation,
		users_initial(&users, config->accounts.list, "",
			config->accounts.default_user),
		&sessions);
	struct input input = {
		.conversation = &conversation,
		.secret = secret,
		.sessions = &sessions,
		.users = &users,
		.power = &power,
		.repeat_fd = -1,
		.revealed = state == PREVIEW_REVEALED,
		.caps_lock = state == PREVIEW_CAPS,
		.focus = menu			      ? INPUT_FOCUS_SESSION
			 : switcher		      ? INPUT_FOCUS_USERS
			 : buttons && power.count > 0 ? INPUT_FOCUS_POWER
						      : INPUT_FOCUS_FIELD,
		.menu_open = menu && sessions.count > 0,
		.highlight = sessions.chosen,
		// Other user, so the glow and the ring show apart
		.user_highlight = users.count,
		// the middle button, reboot by default
		.power_highlight = power.count / 2,
		.user_hover = INPUT_HOVER_NONE,
		.power_hover = state == PREVIEW_CONFIRM && power.count > 0
				       ? (int)power.count - 1
				       : INPUT_HOVER_NONE,
		// as the compositor's keymap would give it
		.layouts = 1,
		.layout = "US",
	};
	converse(&conversation, state);
	struct field field = {
		.timer_fd = -1,
		.failed = state == PREVIEW_FAILED,
	};
	struct user user;
	user_lookup(&user, conversation.user, conversation.user_length);
	struct avatar avatar;
	avatar_init(&avatar, config->accounts.avatar_dir, NULL);
	avatar.file = preview->avatar;
	avatar_show(&avatar, user.login);
	struct clock clock = {.fd = -1};
	struct ui_content content = {
		.config = config,
		.input = &input,
		.conversation = &conversation,
		.field = &field,
		.user = &user,
		.avatar = &avatar,
		.sessions = &sessions,
		.users = &users,
		.power = &power,
		.battery = &battery,
		.wifi = &wifi,
		.hostname = hostname,
		.notice = notice,
	};
	ui_content_start(&content, &clock);
	struct frost frost = {0};
	cairo_surface_t *background =
		paint_background(&content, preview, &frost);
	content.frost = frost.image ? &frost : NULL;
	int status = write_png(&content, background, preview);
	frost_finish(&frost);
	cairo_surface_destroy(background);
	clock_stop(&clock);
	avatar_finish(&avatar);
	secret_destroy(secret);
	return status;
}
