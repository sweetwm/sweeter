#include "greetd/request.h"

#include <stdint.h>
#include <string.h>

enum { HEADER_SIZE = sizeof(uint32_t) };

struct writer {
	struct greetd_frame *frame;
	bool full;
};

static void put(struct writer *w, const char *bytes, size_t length) {
	struct greetd_frame *frame = w->frame;
	if (w->full || length > GREETD_FRAME_MAX - frame->length) {
		w->full = true;
		return;
	}
	memcpy(frame->bytes + frame->length, bytes, length);
	frame->length += length;
}

static void put_text(struct writer *w, const char *text) {
	put(w, text, strlen(text));
}

// one byte inside a JSON string
static void put_escaped(struct writer *w, unsigned char c) {
	static const char digits[] = "0123456789abcdef";
	if (c == '"' || c == '\\') {
		const char escape[2] = {'\\', (char)c};
		put(w, escape, sizeof escape);
	} else if (c < 0x20) {
		const char escape[6] = {
			'\\', 'u', '0', '0', digits[c >> 4], digits[c & 0xf]};
		put(w, escape, sizeof escape);
	} else {
		put(w, (const char *)&c, 1);
	}
}

static void put_string(struct writer *w, const char *text, size_t length) {
	put(w, "\"", 1);
	for (size_t i = 0; i < length; i++) {
		put_escaped(w, (unsigned char)text[i]);
	}
	put(w, "\"", 1);
}

static bool shell_safe(const char *arg, size_t length) {
	if (length == 0) {
		return false;
	}
	for (size_t i = 0; i < length; i++) {
		char c = arg[i];
		bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
			     (c >= '0' && c <= '9') || strchr("_-./=:@%+,", c);
		if (!plain) {
			return false;
		}
	}
	return true;
}

// the shell gives back exactly arg: single quotes, and ' as '\''
static void put_shell_quoted(struct writer *w, const char *arg) {
	size_t length = strlen(arg);
	put(w, "\"", 1);
	if (shell_safe(arg, length)) {
		for (size_t i = 0; i < length; i++) {
			put_escaped(w, (unsigned char)arg[i]);
		}
	} else {
		put(w, "'", 1);
		for (size_t i = 0; i < length; i++) {
			if (arg[i] == '\'') {
				put(w, "'\\\\''", 5);
			} else {
				put_escaped(w, (unsigned char)arg[i]);
			}
		}
		put(w, "'", 1);
	}
	put(w, "\"", 1);
}

static struct writer begin(struct greetd_frame *frame, const char *type) {
	frame->length = HEADER_SIZE;
	struct writer w = {.frame = frame};
	put_text(&w, "{\"type\":\"");
	put_text(&w, type);
	put_text(&w, "\"");
	return w;
}

// the payload length goes first, in native byte order
static bool end(struct writer *w) {
	put(w, "}", 1);
	struct greetd_frame *frame = w->frame;
	if (w->full) {
		explicit_bzero(frame->bytes, sizeof frame->bytes);
		frame->length = 0;
		return false;
	}
	uint32_t payload = (uint32_t)(frame->length - HEADER_SIZE);
	memcpy(frame->bytes, &payload, HEADER_SIZE);
	return true;
}

bool greetd_request_create(
	struct greetd_frame *frame, const char *user, size_t length) {
	struct writer w = begin(frame, "create_session");
	put_text(&w, ",\"username\":");
	put_string(&w, user, length);
	return end(&w);
}

bool greetd_request_answer(
	struct greetd_frame *frame, const char *text, size_t length) {
	struct writer w = begin(frame, "post_auth_message_response");
	if (text) {
		put_text(&w, ",\"response\":");
		put_string(&w, text, length);
	}
	return end(&w);
}

bool greetd_request_start(struct greetd_frame *frame, const char *const *argv,
	size_t argc, const char *const *env, size_t envc) {
	struct writer w = begin(frame, "start_session");
	put_text(&w, ",\"cmd\":[");
	for (size_t i = 0; i < argc; i++) {
		put(&w, ",", i > 0);
		put_shell_quoted(&w, argv[i]);
	}
	put_text(&w, "],\"env\":[");
	for (size_t i = 0; i < envc; i++) {
		put(&w, ",", i > 0);
		put_string(&w, env[i], strlen(env[i]));
	}
	put_text(&w, "]");
	return end(&w);
}

bool greetd_request_cancel(struct greetd_frame *frame) {
	struct writer w = begin(frame, "cancel_session");
	return end(&w);
}
