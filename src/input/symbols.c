#include "input/symbols.h"

#include <stdbool.h>
#include <string.h>

enum {
	NAME_MAX_LENGTH = 256,
	TOKENS_MAX = 16,
};

struct token {
	const char *name;
	size_t length;
	// 0 for none given
	unsigned group;
};

static bool lower(char c) {
	return c >= 'a' && c <= 'z';
}

static bool digit(char c) {
	return c >= '0' && c <= '9';
}

// the quoted name after the keyword, bounded
static const char *find_name(
	const char *keymap, size_t length, size_t *name_length) {
	static const char keyword[] = "xkb_symbols";
	size_t size = sizeof keyword - 1;
	for (size_t at = 0; at + size < length; at++) {
		if (memcmp(keymap + at, keyword, size) != 0) {
			continue;
		}
		size_t i = at + size;
		while (i < length && (keymap[i] == ' ' || keymap[i] == '\t')) {
			i++;
		}
		if (i == at + size || i >= length || keymap[i] != '"') {
			continue;
		}
		const char *name = keymap + i + 1;
		const char *end = memchr(name, '"', length - i - 1);
		if (!end || end - name > NAME_MAX_LENGTH) {
			return NULL;
		}
		*name_length = (size_t)(end - name);
		return name;
	}
	return NULL;
}

// a group number, 1 to SYMBOLS_GROUPS, else 0
static unsigned group_number(const char *text, size_t length) {
	if (length != 1 || !digit(text[0])) {
		return 0;
	}
	unsigned group = (unsigned)(text[0] - '0');
	return group >= 1 && group <= SYMBOLS_GROUPS ? group : 0;
}

static size_t split(const char *name, size_t length, struct token *tokens) {
	size_t count = 0;
	size_t start = 0;
	int depth = 0;
	for (size_t i = 0; i <= length; i++) {
		char c = i < length ? name[i] : '+';
		depth += c == '(' ? 1 : c == ')' ? -1 : 0;
		if (depth != 0 || (c != '+' && c != '_')) {
			continue;
		}
		const char *text = name + start;
		size_t size = i - start;
		start = i + 1;
		const char *colon = memchr(text, ':', size);
		unsigned group = group_number(text, size);
		if (group && count > 0) {
			tokens[count - 1].group = group;
		} else if (size > 0 && count < TOKENS_MAX) {
			size_t base = colon ? (size_t)(colon - text) : size;
			tokens[count++] = (struct token){text, base,
				colon ? group_number(colon + 1, size - base - 1)
				      : 0};
		}
	}
	return count;
}

static void put_code(const struct token *token, char *out) {
	const char *name = token->name;
	size_t length = token->length;
	const char *paren = memchr(name, '(', length);
	if (paren) {
		length = (size_t)(paren - name);
	}
	for (size_t i = length; i > 0; i--) {
		if (name[i - 1] == '/') {
			name += i;
			length -= i;
			break;
		}
	}
	if (length < 2 || length >= SYMBOLS_CODE_SIZE) {
		return;
	}
	for (size_t i = 0; i < length; i++) {
		if (!lower(name[i])) {
			return;
		}
	}
	for (size_t i = 0; i < length; i++) {
		out[i] = (char)(name[i] - 'a' + 'A');
	}
	out[length] = '\0';
}

void symbols_parse(const char *keymap, size_t length, struct symbols *out) {
	*out = (struct symbols){0};
	size_t name_length = 0;
	const char *name = find_name(keymap, length, &name_length);
	if (!name) {
		return;
	}
	struct token tokens[TOKENS_MAX];
	size_t count = split(name, name_length, tokens);
	size_t ungrouped = 0;
	for (size_t i = 0; i < count; i++) {
		unsigned group = tokens[i].group;
		if (group == 0 && ++ungrouped == 2) {
			group = 1;
		}
		if (group > 0 && !out->code[group - 1][0]) {
			put_code(&tokens[i], out->code[group - 1]);
		}
	}
}
