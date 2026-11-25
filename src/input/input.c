#include "input/input.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/timerfd.h>
#include <time.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon-compose.h>
#include <xkbcommon/xkbcommon.h>

#include "greetd/conversation.h"
#include "input/compose.h"
#include "input/internal.h"
#include "input/keyboard.h"
#include "input/secret.h"
#include "input/symbols.h"
#include "log.h"
#include "power/power.h"
#include "sessions/sessions.h"
#include "ui/field.h"
#include "utf8.h"

// through our logger, so its lines look like ours
__attribute__((format(printf, 3, 0))) static void log_xkb(
	struct xkb_context *xkb, enum xkb_log_level level, const char *format,
	va_list args) {
	(void)xkb;
	char line[512];
	if (vsnprintf(line, sizeof line, format, args) < 0) {
		return;
	}
	line[strcspn(line, "\n")] = '\0';
	log_at(level <= XKB_LOG_LEVEL_ERROR ? LOG_WARN : LOG_DEBUG,
		"xkbcommon: %s", line);
}

bool input_init(struct input *input, struct conversation *conversation,
	const struct field *field, struct sessions *sessions,
	const struct users *users, struct power *power) {
	*input = (struct input){
		.conversation = conversation,
		.field = field,
		.sessions = sessions,
		.users = users,
		.power = power,
		.user_hover = INPUT_HOVER_NONE,
		.power_hover = INPUT_HOVER_NONE,
		.repeat_fd = -1,
	};
	// compositor keymaps arrive compiled, so xkb never reads its include
	// paths
	input->xkb = xkb_context_new(XKB_CONTEXT_NO_DEFAULT_INCLUDES);
	if (!input->xkb) {
		log_error("failed to create the xkb context");
		return false;
	}
	xkb_context_set_log_fn(input->xkb, log_xkb);
	input->repeat_fd =
		timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);
	if (input->repeat_fd < 0) {
		log_error("failed to create the key repeat timer: %m");
		return false;
	}
	input->secret = secret_create();
	return input->secret != NULL;
}

void input_finish(struct input *input) {
	if (input->repeat_fd >= 0) {
		close(input->repeat_fd);
	}
	secret_destroy(input->secret);
	xkb_compose_table_unref(input->compose);
	xkb_context_unref(input->xkb);
	*input = (struct input){.repeat_fd = -1};
}

static struct timespec from_ns(int64_t ns) {
	return (struct timespec){
		.tv_sec = (time_t)(ns / 1000000000),
		.tv_nsec = (long)(ns % 1000000000),
	};
}

static void stop_repeat(struct input *input) {
	input->repeat_keyboard = NULL;
	timerfd_settime(input->repeat_fd, 0, &(struct itimerspec){0}, NULL);
}

static void start_repeat(
	struct input *input, struct keyboard *keyboard, uint32_t key) {
	int32_t rate = 0;
	int32_t delay = 0;
	if (!keyboard_repeats(keyboard, key, &rate, &delay)) {
		stop_repeat(input);
		return;
	}
	// a zero it_value disarms the timer
	int64_t delay_ns = (int64_t)delay * 1000000;
	const struct itimerspec spec = {
		.it_value = from_ns(delay_ns > 0 ? delay_ns : 1),
		.it_interval = from_ns(1000000000 / rate),
	};
	if (timerfd_settime(input->repeat_fd, 0, &spec, NULL) != 0) {
		stop_repeat(input);
		return;
	}
	input->repeat_keyboard = keyboard;
	input->repeat_key = key;
}

void input_clear(struct input *input) {
	stop_repeat(input);
	secret_clear(input->secret);
	input->revealed = false;
	input->changed = true;
}

// an empty Enter while a refusal shows would only feed pam_faillock; the
// conversation wipes what it takes
static void submit(struct input *input) {
	stop_repeat(input);
	struct secret *secret = input->secret;
	if ((secret->length > 0 || !input->field->failed) &&
		conversation_submit(input->conversation, secret)) {
		input->revealed = false;
	}
	// a submit may start or end a conversation step either way
	input->changed = true;
}

void input_open_menu(struct input *input) {
	if (input->sessions->count > 0) {
		input->menu_open = true;
		input->highlight = input->sessions->chosen;
		input->menu_changed = input->changed = true;
	}
}

void input_close_menu(struct input *input) {
	if (input->menu_open) {
		input->menu_open = false;
		input->menu_changed = input->changed = true;
	}
}

void input_choose(struct input *input, size_t index) {
	if (index < input->sessions->count) {
		input->sessions->chosen = index;
		input->sessions->picked = input->conversation->user_length == 0;
	}
	input_close_menu(input);
}

void input_hover_session(struct input *input, bool on) {
	if (on != input->session_hover) {
		input->session_hover = on;
		input->changed = true;
	}
}

void input_hover_menu(struct input *input, size_t index) {
	if (input->menu_open && index < input->sessions->count &&
		index != input->highlight) {
		input->highlight = index;
		input->menu_changed = true;
	}
}

// true when the highlight moved, so a held arrow repeats
static bool menu_key(struct input *input, enum key_action action, bool repeat) {
	size_t old = input->highlight;
	switch (action) {
	case KEY_UP:
		input->highlight -= old > 0;
		break;
	case KEY_DOWN:
		input->highlight += old + 1 < input->sessions->count;
		break;
	case KEY_SUBMIT:
		if (!repeat) {
			input_choose(input, old);
		}
		break;
	case KEY_NEXT:
	case KEY_PREVIOUS:
	case KEY_CLEAR:
		input_close_menu(input);
		break;
	case KEY_NONE:
	case KEY_TEXT:
	case KEY_COMPOSED:
	case KEY_BACKSPACE:
	case KEY_LEFT:
	case KEY_RIGHT:
		break;
	}
	input->menu_changed |= input->highlight != old;
	return input->highlight != old;
}

static bool edits(enum key_action action) {
	return action == KEY_TEXT || action == KEY_BACKSPACE ||
	       action == KEY_CLEAR;
}

// true while the key should repeat: a repeat never submits, so a held Enter
// is one attempt, and an edit that changed nothing ends it
static bool field_key(struct input *input, enum key_action action,
	const char *text, bool repeat) {
	struct secret *secret = input->secret;
	bool changed = false;
	switch (action) {
	case KEY_TEXT:
	case KEY_COMPOSED:
		// input past the limit is dropped
		changed = secret_append(secret, text, strlen(text));
		break;
	case KEY_BACKSPACE:
		changed = secret_backspace(secret);
		break;
	case KEY_CLEAR:
		changed = secret->length > 0;
		secret_clear(secret);
		break;
	case KEY_SUBMIT:
		if (!repeat) {
			submit(input);
		}
		break;
	case KEY_NONE:
	case KEY_NEXT:
	case KEY_PREVIOUS:
	case KEY_UP:
	case KEY_DOWN:
	case KEY_LEFT:
	case KEY_RIGHT:
		break;
	}
	input->changed |= changed;
	return changed && edits(action);
}

static bool handle(struct input *input, struct keyboard *keyboard, uint32_t key,
	bool repeat) {
	char text[KEY_TEXT_SIZE];
	enum key_action action =
		keyboard_translate(keyboard, key, text, sizeof text);
	bool repeats = false;
	if (input->menu_open) {
		repeats = menu_key(input, action, repeat);
	} else if (!input_focus_key(input, action, repeat, &repeats)) {
		repeats = field_key(input, action, text, repeat);
	}
	explicit_bzero(text, sizeof text);
	return repeats;
}

void input_load_compose(struct input *input) {
	if (!input->compose_loaded) {
		input->compose_loaded = true;
		input->compose = compose_load(input->xkb);
	}
}

void input_press(struct input *input, struct keyboard *keyboard, uint32_t key) {
	struct conversation *conversation = input->conversation;
	bool escape = keyboard_is_escape(keyboard, key);
	input->changed |= power_dismiss(input->power);
	if (escape && input->menu_open) {
		input_close_menu(input);
		return;
	}
	if (escape && power_disarm(input->power)) {
		input->power_changed = true;
		return;
	}
	// Escape goes back a step, and what was typed goes with it
	if (escape && conversation_escape(conversation)) {
		input_clear(input);
		return;
	}
	if (conversation_checking(conversation)) {
		return;
	}
	input_load_compose(input);
	// a modifier leaves the held key repeating
	if (handle(input, keyboard, key, false)) {
		start_repeat(input, keyboard, key);
	}
}

void input_release(
	struct input *input, const struct keyboard *keyboard, uint32_t key) {
	if (input->repeat_keyboard == keyboard && input->repeat_key == key) {
		stop_repeat(input);
	}
}

void input_forget(struct input *input, const struct keyboard *keyboard) {
	if (input->repeat_keyboard == keyboard) {
		stop_repeat(input);
	}
}

void input_repeat(struct input *input) {
	uint64_t expirations = 0;
	if (read(input->repeat_fd, &expirations, sizeof expirations) !=
			(ssize_t)sizeof expirations ||
		!input->repeat_keyboard) {
		return;
	}
	if (!handle(input, input->repeat_keyboard, input->repeat_key, true)) {
		stop_repeat(input);
	}
}

static const char *unique_code(const struct symbols *symbols,
	xkb_layout_index_t count, xkb_layout_index_t active) {
	if (active >= SYMBOLS_GROUPS || !symbols->code[active][0]) {
		return NULL;
	}
	for (xkb_layout_index_t i = 0; i < count && i < SYMBOLS_GROUPS; i++) {
		if (i != active &&
			strcmp(symbols->code[i], symbols->code[active]) == 0) {
			return NULL;
		}
	}
	return symbols->code[active];
}

// the layout's code, else the keymap's name for it, the compositor's text
static void follow_layout(struct input *input, struct xkb_state *state,
	const struct symbols *symbols) {
	struct xkb_keymap *keymap = xkb_state_get_keymap(state);
	xkb_layout_index_t count = xkb_keymap_num_layouts(keymap);
	xkb_layout_index_t active =
		xkb_state_serialize_layout(state, XKB_STATE_LAYOUT_EFFECTIVE);
	const char *name = unique_code(symbols, count, active);
	if (!name && active < count) {
		name = xkb_keymap_layout_get_name(keymap, active);
	}
	char layout[INPUT_LAYOUT_SIZE];
	size_t length =
		name ? utf8_line(name, strlen(name), layout, sizeof layout - 1)
		     : 0;
	layout[length] = '\0';
	if (length == 0) {
		snprintf(layout, sizeof layout, "Layout %u", active + 1);
	}
	if (count != input->layouts || strcmp(layout, input->layout) != 0) {
		input->layouts = count;
		memcpy(input->layout, layout, sizeof layout);
		input->layout_changed = true;
	}
}

// Shift and the like change nothing on screen, so they cost no draw
void input_status(struct input *input, struct xkb_state *state,
	const struct symbols *symbols) {
	bool caps = xkb_state_mod_name_is_active(state, XKB_MOD_NAME_CAPS,
			    XKB_STATE_MODS_LOCKED) > 0;
	if (caps != input->caps_lock) {
		input->caps_lock = caps;
		input->changed = true;
	}
	follow_layout(input, state, symbols);
}

void input_submit(struct input *input) {
	input_close_menu(input);
	if (!conversation_checking(input->conversation)) {
		submit(input);
	}
}

void input_toggle_reveal(struct input *input) {
	if (!conversation_checking(input->conversation)) {
		input->revealed = !input->revealed;
		input->changed = true;
	}
}

void input_toggle_menu(struct input *input) {
	if (input->menu_open) {
		input_close_menu(input);
	} else if (!conversation_checking(input->conversation)) {
		input_open_menu(input);
	}
}
