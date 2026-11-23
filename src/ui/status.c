#include "config/config.h"
#include "greetd/conversation.h"
#include "input/input.h"
#include "power/power.h"
#include "render/icon.h"
#include "render/text.h"
#include "sessions/sessions.h"
#include "ui/internal.h"
#include "ui/ui.h"
#include "wayland/scale.h"

enum status_kind {
	STATUS_NONE,
	STATUS_POWER,
	STATUS_INFO,
	STATUS_ERROR,
	STATUS_CAPS_LOCK,
	STATUS_NOTICE,
	STATUS_OFFLINE,
	STATUS_SESSIONS,
};

// a failed power command answers the last press, greetd explains the
// attempt, Caps Lock fails it, the setup can wait
static enum status_kind status(
	const struct ui_content *content, const char **text) {
	static const char *const failures[POWER_ACTIONS] = {
		"Suspend failed", "Reboot failed", "Shut down failed"};
	const struct conversation *c = content->conversation;
	enum power_action failed = content->power->failed;
	if (failed < POWER_ACTIONS) {
		*text = failures[failed];
		return STATUS_POWER;
	}
	if (c->note[0]) {
		*text = c->note;
		return c->note_error ? STATUS_ERROR : STATUS_INFO;
	}
	if (content->input->caps_lock) {
		*text = "Caps Lock is on";
		return STATUS_CAPS_LOCK;
	}
	if (content->notice[0]) {
		*text = content->notice;
		return STATUS_NOTICE;
	}
	if (c->offline) {
		*text = c->offline;
		return STATUS_OFFLINE;
	}
	const struct sessions *sessions = content->sessions;
	// the console is last, so first means alone
	if (sessions->list[0].console || sessions->fallback) {
		*text = sessions->fallback ? "No session files; using "
					     "session.command"
					   : "No graphical sessions found";
		return STATUS_SESSIONS;
	}
	return STATUS_NONE;
}

// greetd's text and the notice are plain text, never markup
void ui_draw_status(struct ui *ui, cairo_t *cr, int32_t width) {
	const struct config *config = ui->content->config;
	double s = scale_factor(ui->scale);
	double y = ui_theme.status_centre * s;
	const char *text = NULL;
	enum status_kind kind = status(ui->content, &text);
	struct color color = config->theme.error;
	switch (kind) {
	case STATUS_NONE:
		return;
	case STATUS_INFO:
		color = config->theme.muted;
		break;
	case STATUS_CAPS_LOCK:
	case STATUS_NOTICE:
	case STATUS_SESSIONS:
		color = config->theme.warning;
		break;
	case STATUS_POWER:
	case STATUS_ERROR:
	case STATUS_OFFLINE:
		break;
	}
	text_set(ui->status, text);
	ui_set_source(cr, color, 1);
	if (kind != STATUS_CAPS_LOCK) {
		text_draw_centred(cr, ui->status, width, y);
		return;
	}
	PangoRectangle logical;
	pango_layout_get_extents(ui->status, NULL, &logical);
	double icon = ui_theme.caps_size * s;
	double gap = ui_theme.caps_gap * s;
	double x =
		(width - icon - gap - logical.width / (double)PANGO_SCALE) / 2;
	icon_caps(cr, x + icon / 2, y, icon);
	text_draw(cr, ui->status, x + icon + gap, y);
}
