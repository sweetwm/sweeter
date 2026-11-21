#include "state/state.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "fs/file.h"
#include "log.h"
#include "utf8.h"

static bool take(char *out, size_t size, const char *text, size_t length) {
	if (length == 0 || length >= size || !utf8_is_plain(text, length)) {
		return false;
	}
	memcpy(out, text, length);
	out[length] = '\0';
	return true;
}

static bool starts(const char *line, size_t size, const char *prefix,
	size_t prefix_length) {
	return size >= prefix_length &&
	       memcmp(line, prefix, prefix_length) == 0;
}

static bool parse_line(struct state *state, const char *line, size_t size) {
	if (starts(line, size, "user=", 5)) {
		return take(
			state->user, sizeof state->user, line + 5, size - 5);
	}
	if (!starts(line, size, "session=", 8) ||
		state->count == STATE_SESSIONS_MAX) {
		return false;
	}
	const char *login = line + 8;
	const char *colon = memchr(login, ':', size - 8);
	if (!colon) {
		return false;
	}
	struct state_session *s = &state->sessions[state->count++];
	size_t login_length = (size_t)(colon - login);
	return take(s->login, sizeof s->login, login, login_length) &&
	       take(s->id, sizeof s->id, colon + 1, size - 9 - login_length);
}

bool state_parse(const char *text, size_t length, struct state *state) {
	*state = (struct state){0};
	for (size_t at = 0; at < length;) {
		const char *line = text + at;
		const char *newline = memchr(line, '\n', length - at);
		size_t size = newline ? (size_t)(newline - line) : length - at;
		at += size + 1;
		if (size > 0 && !parse_line(state, line, size)) {
			*state = (struct state){0};
			return false;
		}
	}
	return true;
}

size_t state_format(const struct state *state, char *out, size_t size) {
	int length = 0;
	if (state->user[0]) {
		length = snprintf(out, size, "user=%s\n", state->user);
	}
	for (size_t i = 0; i < state->count; i++) {
		if (length < 0 || (size_t)length >= size) {
			return 0;
		}
		const struct state_session *s = &state->sessions[i];
		int n = snprintf(out + length, size - (size_t)length,
			"session=%s:%s\n", s->login, s->id);
		length = n < 0 ? -1 : length + n;
	}
	return length < 0 || (size_t)length >= size ? 0 : (size_t)length;
}

const char *state_session(const struct state *state, const char *login) {
	for (size_t i = 0; i < state->count; i++) {
		if (strcmp(state->sessions[i].login, login) == 0) {
			return state->sessions[i].id;
		}
	}
	return NULL;
}

// what the parser would refuse is never written
void state_remember(struct state *state, const char *login, const char *id) {
	struct state_session entry = {0};
	if (strchr(login, ':') ||
		!take(entry.login, sizeof entry.login, login, strlen(login))) {
		return;
	}
	memcpy(state->user, entry.login, sizeof state->user);
	struct state_session *list = state->sessions;
	for (size_t i = 0; i < state->count; i++) {
		if (strcmp(list[i].login, login) == 0) {
			memmove(&list[i], &list[i + 1],
				(state->count - i - 1) * sizeof list[0]);
			list[--state->count] = (struct state_session){0};
			break;
		}
	}
	if (!take(entry.id, sizeof entry.id, id, strlen(id))) {
		return;
	}
	// the oldest goes when the list is full
	size_t kept = state->count < STATE_SESSIONS_MAX
			      ? state->count
			      : STATE_SESSIONS_MAX - 1;
	memmove(&list[1], &list[0], kept * sizeof list[0]);
	list[0] = entry;
	state->count = kept + 1;
}

static bool path_in(
	char *path, size_t size, const char *dir, const char *name) {
	int length = snprintf(path, size, "%s/%s", dir, name);
	return dir[0] && length > 0 && (size_t)length < size;
}

void state_load(struct state *state, const char *dir) {
	*state = (struct state){0};
	char path[PATH_MAX];
	if (!path_in(path, sizeof path, dir, "state")) {
		return;
	}
	char error[256] = "";
	char *text = NULL;
	size_t length = 0;
	switch (file_read(
		path, STATE_FILE_MAX, &text, &length, error, sizeof error)) {
	case FILE_OK:
		if (!state_parse(text, length, state)) {
			log_warn(
				"%s is not a state file; starting fresh", path);
		}
		break;
	case FILE_MISSING:
		break;
	case FILE_FAILED:
		log_warn("%s: %s; starting fresh", path, error);
		break;
	}
	free(text);
}

// the temporary file is synced before the rename, so a crash leaves the old
// state or the new one
static bool replace(int dir, const char *text, size_t length) {
	int fd = openat(dir, "state.tmp",
		O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW |
			O_NOCTTY,
		0600);
	if (fd < 0) {
		return false;
	}
	bool written = fchmod(fd, 0600) == 0 &&
		       file_write_all(fd, text, length) && fdatasync(fd) == 0;
	int error = errno;
	if (close(fd) != 0 && written) {
		error = errno;
		written = false;
	}
	if (written) {
		if (renameat(dir, "state.tmp", dir, "state") == 0) {
			return true;
		}
		error = errno;
	}
	unlinkat(dir, "state.tmp", 0);
	errno = error;
	return false;
}

bool state_save(const struct state *state, const char *dir) {
	char text[STATE_FILE_MAX];
	size_t length = state_format(state, text, sizeof text);
	if (!dir[0]) {
		return true;
	}
	if (length == 0 && state->user[0]) {
		log_warn("the state does not fit %d bytes", STATE_FILE_MAX);
		return false;
	}
	int fd = mkdir(dir, 0700) == 0 || errno == EEXIST
			 ? open(dir, O_RDONLY | O_DIRECTORY | O_NOFOLLOW |
					     O_CLOEXEC)
			 : -1;
	if (fd < 0 || !replace(fd, text, length)) {
		log_warn("failed to remember the login in %s: %m", dir);
		if (fd >= 0) {
			close(fd);
		}
		return false;
	}
	close(fd);
	return true;
}
