#include "greetd/reply.h"

#include <stdint.h>
#include <string.h>

enum {
	// longer than any key or enum value we look for
	WORD_MAX = 32,
};

struct cursor {
	const char *at;
	const char *end;
};

// the raw text between a string's quotes, escapes checked
struct span {
	const char *start;
	const char *end;
};

static void skip_space(struct cursor *c) {
	while (c->at < c->end && *c->at && strchr(" \t\n\r", *c->at)) {
		c->at++;
	}
}

static bool eat(struct cursor *c, char wanted) {
	skip_space(c);
	if (c->at < c->end && *c->at == wanted) {
		c->at++;
		return true;
	}
	return false;
}

static int hex(char c) {
	if (c >= '0' && c <= '9') {
		return c - '0';
	}
	if (c >= 'a' && c <= 'f') {
		return c - 'a' + 10;
	}
	if (c >= 'A' && c <= 'F') {
		return c - 'A' + 10;
	}
	return -1;
}

// four hex digits at text, which the scan has already checked
static uint32_t hex4(const char *text) {
	uint32_t value = 0;
	for (int i = 0; i < 4; i++) {
		value = value << 4 | (uint32_t)hex(text[i]);
	}
	return value;
}

static bool scan_string(struct cursor *c, struct span *out) {
	if (!eat(c, '"')) {
		return false;
	}
	const char *start = c->at;
	while (c->at < c->end) {
		char ch = *c->at++;
		if (ch == '"') {
			*out = (struct span){start, c->at - 1};
			return true;
		}
		if ((unsigned char)ch < 0x20) {
			return false;
		}
		if (ch != '\\') {
			continue;
		}
		if (c->at == c->end) {
			return false;
		}
		char escape = *c->at++;
		if (escape == 'u') {
			for (int i = 0; i < 4; i++, c->at++) {
				if (c->at == c->end || hex(*c->at) < 0) {
					return false;
				}
			}
		} else if (!escape || !strchr("\"\\/bfnrt", escape)) {
			return false;
		}
	}
	return false;
}

static size_t put_code(uint32_t code, char out[4]) {
	if (code < 0x80) {
		out[0] = (char)code;
		return 1;
	}
	if (code < 0x800) {
		out[0] = (char)(0xc0 | code >> 6);
		out[1] = (char)(0x80 | (code & 0x3f));
		return 2;
	}
	if (code < 0x10000) {
		out[0] = (char)(0xe0 | code >> 12);
		out[1] = (char)(0x80 | (code >> 6 & 0x3f));
		out[2] = (char)(0x80 | (code & 0x3f));
		return 3;
	}
	out[0] = (char)(0xf0 | code >> 18);
	out[1] = (char)(0x80 | (code >> 12 & 0x3f));
	out[2] = (char)(0x80 | (code >> 6 & 0x3f));
	out[3] = (char)(0x80 | (code & 0x3f));
	return 4;
}

// a \u escape at p, joined with a following low surrogate; a lone surrogate
// becomes U+FFFD
static uint32_t unicode(const char **p, const char *end) {
	uint32_t code = hex4(*p);
	*p += 4;
	if (code >= 0xd800 && code <= 0xdbff && end - *p >= 6 &&
		(*p)[0] == '\\' && (*p)[1] == 'u') {
		uint32_t low = hex4(*p + 2);
		if (low >= 0xdc00 && low <= 0xdfff) {
			*p += 6;
			return 0x10000 + ((code - 0xd800) << 10) +
			       (low - 0xdc00);
		}
	}
	return code >= 0xd800 && code <= 0xdfff ? 0xfffd : code;
}

// decoded text is never longer than the raw span; stops before what does not
// fit in max
static size_t decode(struct span s, char *out, size_t max) {
	static const char from[] = "\"\\/bfnrt";
	static const char to[] = "\"\\/\b\f\n\r\t";
	size_t length = 0;
	const char *p = s.start;
	while (p < s.end) {
		char bytes[4];
		size_t n = 1;
		bytes[0] = *p++;
		if (bytes[0] == '\\') {
			char escape = *p++;
			if (escape == 'u') {
				n = put_code(unicode(&p, s.end), bytes);
			} else {
				bytes[0] = to[strchr(from, escape) - from];
			}
		}
		if (n > max - length) {
			break;
		}
		memcpy(out + length, bytes, n);
		length += n;
	}
	return length;
}

static bool span_is(struct span s, const char *word) {
	char text[WORD_MAX];
	if (s.end - s.start > WORD_MAX) {
		return false;
	}
	size_t length = decode(s, text, sizeof text);
	return length == strlen(word) && memcmp(text, word, length) == 0;
}

// what an unknown key holds; nesting is counted, never recursed into
static bool skip_value(struct cursor *c) {
	skip_space(c);
	if (c->at == c->end) {
		return false;
	}
	struct span ignored;
	if (*c->at == '"') {
		return scan_string(c, &ignored);
	}
	if (*c->at == '{' || *c->at == '[') {
		size_t depth = 0;
		while (c->at < c->end) {
			char ch = *c->at;
			if (ch == '"') {
				if (!scan_string(c, &ignored)) {
					return false;
				}
				continue;
			}
			c->at++;
			if (ch == '{' || ch == '[') {
				depth++;
			} else if ((ch == '}' || ch == ']') && --depth == 0) {
				return true;
			}
		}
		return false;
	}
	// a number, true, false or null runs to the next delimiter
	const char *start = c->at;
	while (c->at < c->end && !strchr(" \t\n\r,:{}[]\"", *c->at)) {
		c->at++;
	}
	return c->at > start;
}

enum field {
	FIELD_TYPE,
	FIELD_ERROR_TYPE,
	FIELD_DESCRIPTION,
	FIELD_MESSAGE_TYPE,
	FIELD_MESSAGE,
	FIELD_COUNT,
};

static const char *const field_names[FIELD_COUNT] = {
	"type",
	"error_type",
	"description",
	"auth_message_type",
	"auth_message",
};

struct fields {
	struct span value[FIELD_COUNT];
	bool found[FIELD_COUNT];
};

// a flat object: our keys must hold strings, others may hold anything
static bool scan_object(struct cursor *c, struct fields *fields) {
	if (!eat(c, '{')) {
		return false;
	}
	if (eat(c, '}')) {
		return true;
	}
	do {
		struct span key;
		if (!scan_string(c, &key) || !eat(c, ':')) {
			return false;
		}
		int field = 0;
		while (field < FIELD_COUNT &&
			!span_is(key, field_names[field])) {
			field++;
		}
		if (field == FIELD_COUNT) {
			if (!skip_value(c)) {
				return false;
			}
		} else if (scan_string(c, &fields->value[field])) {
			fields->found[field] = true;
		} else {
			return false;
		}
	} while (eat(c, ','));
	if (!eat(c, '}')) {
		return false;
	}
	skip_space(c);
	return c->at == c->end;
}

static bool pick(const struct fields *fields, enum field type_field,
	enum field text_field, const char *const names[],
	const enum greetd_reply_type types[], size_t count,
	struct greetd_reply *reply) {
	if (!fields->found[type_field] || !fields->found[text_field]) {
		return false;
	}
	for (size_t i = 0; i < count; i++) {
		if (span_is(fields->value[type_field], names[i])) {
			reply->type = types[i];
			reply->length = decode(fields->value[text_field],
				reply->text, sizeof reply->text - 1);
			reply->text[reply->length] = '\0';
			return true;
		}
	}
	return false;
}

bool greetd_reply_parse(
	const char *json, size_t length, struct greetd_reply *reply) {
	static const char *const errors[] = {"error", "auth_error"};
	static const enum greetd_reply_type error_types[] = {
		GREETD_ERROR, GREETD_AUTH_ERROR};
	static const char *const messages[] = {
		"visible", "secret", "info", "error"};
	static const enum greetd_reply_type message_types[] = {
		GREETD_PROMPT_VISIBLE, GREETD_PROMPT_SECRET, GREETD_NOTE_INFO,
		GREETD_NOTE_ERROR};

	*reply = (struct greetd_reply){0};
	struct cursor c = {json, json + length};
	struct fields fields = {0};
	if (!scan_object(&c, &fields) || !fields.found[FIELD_TYPE]) {
		return false;
	}
	struct span type = fields.value[FIELD_TYPE];
	if (span_is(type, "success")) {
		reply->type = GREETD_SUCCESS;
		return true;
	}
	if (span_is(type, "error")) {
		return pick(&fields, FIELD_ERROR_TYPE, FIELD_DESCRIPTION,
			errors, error_types, 2, reply);
	}
	if (span_is(type, "auth_message")) {
		return pick(&fields, FIELD_MESSAGE_TYPE, FIELD_MESSAGE,
			messages, message_types, 4, reply);
	}
	return false;
}
