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

#include "accounts/users.h"
#include "greetd/conversation.h"
#include "input/compose.h"
#include "input/keyboard.h"
#include "input/secret.h"
#include "log.h"
#include "sessions/sessions.h"
#include "ui/field.h"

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
	const struct users *users) {
	*input = (struct input){
		.conversation = conversation,
		.field = field,
		.sessions = sessions,
		.users = users,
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

static void clear(struct input *input) {
	stop_repeat(input);
	secret_clear(input->secret);
	input->revealed = false;
	input->changed = true;
}

// an empty Enter while a refusal shows would only feed pam_faillock
static void submit(struct input *input) {
	stop_repeat(input);
	struct secret *secret = input->secret;
	if ((secret->length > 0 || !input->field->failed) &&
		conversation_submit(input->conversation, secret)) {
		clear(input);
	}
	// a submit may start or end a conversation step either way
	input->changed = true;
}

static void open_menu(struct input *input) {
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
	}
	input_close_menu(input);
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

size_t input_user_shown(const struct input *input) {
	return users_find(input->users, input->conversation->user);
}

static void set_focus(struct input *input, enum input_focus focus) {
	if (focus == input->focus) {
		return;
	}
	if (focus == INPUT_FOCUS_USERS) {
		input->user_highlight = input_user_shown(input);
	}
	input->users_changed |=
		focus == INPUT_FOCUS_USERS || input->focus == INPUT_FOCUS_USERS;
	input->focus = focus;
	input->changed = true;
}

// Tab's order, without the selector when there is no session
static void move_focus(struct input *input, bool back) {
	enum input_focus focus = input->focus;
	do {
		focus = (enum input_focus)(
			(focus + (back ? INPUT_FOCUSES - 1 : 1)) %
			INPUT_FOCUSES);
	} while (focus == INPUT_FOCUS_SESSION && input->sessions->count == 0);
	set_focus(input, focus);
}

void input_pick_user(struct input *input, size_t index) {
	const struct users *users = input->users;
	const char *login =
		index < users->count ? users->list[index].login : "";
	if (conversation_switch(input->conversation, login, strlen(login))) {
		clear(input);
	}
	set_focus(input, INPUT_FOCUS_FIELD);
}

// true when the highlight moved, so a held arrow repeats
static bool users_key(
	struct input *input, enum key_action action, bool repeat) {
	size_t old = input->user_highlight;
	if (action == KEY_LEFT || action == KEY_UP) {
		input->user_highlight -= old > 0;
	} else if (action == KEY_RIGHT || action == KEY_DOWN) {
		input->user_highlight += old < input->users->count;
	} else if (!repeat) {
		input_pick_user(input, old);
	}
	input->users_changed |= input->user_highlight != old;
	return input->user_highlight != old;
}

static bool focus_key(struct input *input, enum key_action action, bool repeat,
	bool *repeats) {
	if (action == KEY_NEXT || action == KEY_PREVIOUS) {
		move_focus(input, action == KEY_PREVIOUS);
		return true;
	}
	if (input->focus == INPUT_FOCUS_FIELD) {
		return false;
	}
	switch (action) {
	case KEY_SUBMIT:
	case KEY_UP:
	case KEY_DOWN:
	case KEY_LEFT:
	case KEY_RIGHT:
		if (input->focus == INPUT_FOCUS_USERS) {
			*repeats = users_key(input, action, repeat);
		} else if (action != KEY_LEFT && action != KEY_RIGHT) {
			open_menu(input);
		}
		return true;
	case KEY_TEXT:
	case KEY_COMPOSED:
	case KEY_BACKSPACE:
		set_focus(input, INPUT_FOCUS_FIELD);
		return false;
	case KEY_NONE:
	case KEY_CLEAR:
	case KEY_NEXT:
	case KEY_PREVIOUS:
		break;
	}
	return false;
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
	} else if (!focus_key(input, action, repeat, &repeats)) {
		repeats = field_key(input, action, text, repeat);
	}
	explicit_bzero(text, sizeof text);
	return repeats;
}

void input_press(struct input *input, struct keyboard *keyboard, uint32_t key) {
	struct conversation *conversation = input->conversation;
	bool escape = keyboard_is_escape(keyboard, key);
	if (escape && input->menu_open) {
		input_close_menu(input);
		return;
	}
	// Escape goes back a step, and what was typed goes with it
	if (escape && conversation_escape(conversation)) {
		clear(input);
		return;
	}
	if (conversation_checking(conversation)) {
		return;
	}
	if (!input->compose_loaded) {
		input->compose_loaded = true;
		input->compose = compose_load(input->xkb);
	}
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

// Shift and the like change nothing on screen, so they cost no draw
void input_status(struct input *input, struct xkb_state *state) {
	bool caps = xkb_state_mod_name_is_active(state, XKB_MOD_NAME_CAPS,
			    XKB_STATE_MODS_LOCKED) > 0;
	if (caps != input->caps_lock) {
		input->caps_lock = caps;
		input->changed = true;
	}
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
		open_menu(input);
	}
}
