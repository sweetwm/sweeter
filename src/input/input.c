#include "input/input.h"

#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/timerfd.h>
#include <time.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon-compose.h>
#include <xkbcommon/xkbcommon.h>

#include "greetd/conversation.h"
#include "input/keyboard.h"
#include "input/secret.h"
#include "log.h"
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
	const struct field *field) {
	*input = (struct input){
		.conversation = conversation,
		.field = field,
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

// a FIFO among the Compose files would block the loop as xkbcommon reads it
static bool user_files_regular(void) {
	char paths[3][PATH_MAX] = {{0}};
	const char *file = getenv("XCOMPOSEFILE");
	const char *xdg = getenv("XDG_CONFIG_HOME");
	const char *home = getenv("HOME");
	// past PATH_MAX xkbcommon cannot open it either, so it is not checked
	int length[3] = {0};
	if (file) {
		length[0] = snprintf(paths[0], PATH_MAX, "%s", file);
	}
	if (xdg && xdg[0] == '/') {
		length[1] = snprintf(paths[1], PATH_MAX, "%s/XCompose", xdg);
	} else if (home) {
		length[1] = snprintf(
			paths[1], PATH_MAX, "%s/.config/XCompose", home);
	}
	if (home) {
		length[2] = snprintf(paths[2], PATH_MAX, "%s/.XCompose", home);
	}
	for (size_t i = 0; i < 3; i++) {
		struct stat info;
		if (length[i] > 0 && length[i] < PATH_MAX &&
			stat(paths[i], &info) == 0 && !S_ISREG(info.st_mode)) {
			log_warn("%s is not a regular file", paths[i]);
			return false;
		}
	}
	return true;
}

// the locale xkbcommon documents for Compose
static const char *compose_locale(void) {
	const char *names[] = {"LC_ALL", "LC_CTYPE", "LANG"};
	for (size_t i = 0; i < 3; i++) {
		const char *value = getenv(names[i]);
		if (value && value[0]) {
			return value;
		}
	}
	return "C";
}

static void load_compose(struct input *input) {
	input->compose_loaded = true;
	const char *locale = compose_locale();
	if (user_files_regular()) {
		input->compose = xkb_compose_table_new_from_locale(
			input->xkb, locale, XKB_COMPOSE_COMPILE_NO_FLAGS);
	}
	if (!input->compose) {
		log_warn("no Compose table for locale \"%s\"; dead keys and "
			 "Compose type nothing",
			locale);
	}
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

static bool edits(enum key_action action) {
	return action == KEY_TEXT || action == KEY_BACKSPACE ||
	       action == KEY_CLEAR;
}

// true while the key should repeat: a repeat never submits, so a held Enter
// is one attempt, and an edit that changed nothing ends it
static bool handle(struct input *input, struct keyboard *keyboard, uint32_t key,
	bool repeat) {
	char text[KEY_TEXT_SIZE];
	enum key_action action =
		keyboard_translate(keyboard, key, text, sizeof text);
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
		break;
	}
	explicit_bzero(text, sizeof text);
	input->changed |= changed;
	return changed && edits(action);
}

void input_press(struct input *input, struct keyboard *keyboard, uint32_t key) {
	struct conversation *conversation = input->conversation;
	// Escape goes back a step, and what was typed goes with it
	if (keyboard_is_escape(keyboard, key) &&
		conversation_escape(conversation)) {
		clear(input);
		return;
	}
	if (conversation_checking(conversation)) {
		return;
	}
	if (!input->compose_loaded) {
		load_compose(input);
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
