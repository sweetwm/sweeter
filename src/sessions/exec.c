#include "sessions/exec.h"

#include <string.h>

struct split {
	const char *text;
	size_t length;
	size_t at;
	struct command *command;
	size_t used;
};

static bool put(struct split *s, char c) {
	if (s->used == COMMAND_SIZE) {
		return false;
	}
	s->command->bytes[s->used++] = c;
	return true;
}

static bool blank(char c) {
	return c == ' ' || c == '\t';
}

// inside quotes a backslash escapes only ", `, $ and itself
static bool quoted(struct split *s) {
	s->at++;
	while (s->at < s->length && s->text[s->at] != '"') {
		char c = s->text[s->at++];
		if (c == '\\' && s->at < s->length && s->text[s->at] &&
			strchr("\"`$\\", s->text[s->at])) {
			c = s->text[s->at++];
		}
		if (c == '\0' || !put(s, c)) {
			return false;
		}
	}
	if (s->at == s->length) {
		return false;
	}
	s->at++;
	return true;
}

// %% is a percent sign; the codes for files, URLs, the icon, the name and the
// entry's path are dropped, since a session gets none of them
static bool field_code(struct split *s) {
	if (s->at + 1 == s->length) {
		return false;
	}
	char code = s->text[s->at + 1];
	s->at += 2;
	if (code == '%') {
		return put(s, '%');
	}
	return code && strchr("fFuUdDnNickvm", code);
}

static bool argument(struct split *s) {
	struct command *command = s->command;
	size_t start = s->used;
	bool had_quotes = false;
	while (s->at < s->length && !blank(s->text[s->at])) {
		char c = s->text[s->at];
		bool ok = true;
		if (c == '"') {
			had_quotes = true;
			ok = quoted(s);
		} else if (c == '%') {
			ok = field_code(s);
		} else {
			ok = c != '\0' && put(s, c);
			s->at++;
		}
		if (!ok) {
			return false;
		}
	}
	// an argument that was only field codes goes, a quoted "" stays
	if (s->used == start && !had_quotes) {
		return true;
	}
	if (command->count == COMMAND_ARGS_MAX || !put(s, '\0')) {
		return false;
	}
	command->argv[command->count++] = command->bytes + start;
	return true;
}

bool exec_split(const char *text, size_t length, struct command *command) {
	*command = (struct command){0};
	struct split s = {
		.text = text,
		.length = length,
		.command = command,
	};
	for (;;) {
		while (s.at < length && blank(text[s.at])) {
			s.at++;
		}
		if (s.at == length) {
			return true;
		}
		if (!argument(&s)) {
			*command = (struct command){0};
			return false;
		}
	}
}
