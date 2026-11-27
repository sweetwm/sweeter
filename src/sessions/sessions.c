#include "sessions/sessions.h"

#include <assert.h>
#include <dirent.h>
#include <limits.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "config/config.h"
#include "fs/file.h"
#include "log.h"
#include "utf8.h"

enum {
	ENTRY_FILE_MAX = 64 * 1024,
	SEEN_MAX = 64,
};

static_assert((int)CONFIG_COMMAND_SIZE <= (int)ENTRY_EXEC_SIZE,
	"session.command must fit a session's Exec");

static const char suffix[] = ".desktop";

struct scan {
	struct sessions *sessions;
	char seen[SEEN_MAX][ENTRY_TEXT_SIZE];
	size_t seen_count;
	bool full;
};

static bool first_seen(struct scan *scan, const char *id) {
	for (size_t i = 0; i < scan->seen_count; i++) {
		if (strcmp(scan->seen[i], id) == 0) {
			return false;
		}
	}
	snprintf(scan->seen[scan->seen_count++], ENTRY_TEXT_SIZE, "%s", id);
	return true;
}

static void read_entry(struct scan *scan, const char *path, const char *id) {
	struct sessions *sessions = scan->sessions;
	struct session *session = &sessions->list[sessions->count];
	char *data = NULL;
	size_t length = 0;
	char error[256] = "missing";
	if (file_read(path, ENTRY_FILE_MAX, &data, &length, error,
		    sizeof error) != FILE_OK) {
		log_warn("skipping %s: %s", path, error);
		return;
	}
	bool parsed = entry_parse(data, length, &session->entry);
	free(data);
	if (!parsed) {
		log_warn("skipping %s: not a desktop entry with a Name and a "
			 "valid Exec",
			path);
	} else if (session->entry.hidden) {
		log_debug("skipping %s: hidden", path);
	} else if (session->entry.try_exec[0] &&
		   !file_program_found(session->entry.try_exec)) {
		log_info("skipping %s: TryExec %s is not installed", path,
			session->entry.try_exec);
	} else {
		snprintf(session->id, sizeof session->id, "%s", id);
		sessions->count++;
	}
}

static void add(struct scan *scan, const char *dir, const char *file) {
	size_t length = strlen(file);
	size_t id_length = length - (sizeof suffix - 1);
	char id[ENTRY_TEXT_SIZE];
	if (length <= sizeof suffix - 1 ||
		strcmp(file + id_length, suffix) != 0 ||
		id_length >= sizeof id || !utf8_is_plain(file, id_length)) {
		return;
	}
	if (scan->sessions->count == SESSIONS_MAX ||
		scan->seen_count == SEEN_MAX) {
		if (!scan->full) {
			log_warn("more session files than the %d shown; the "
				 "rest are left out",
				SESSIONS_MAX);
		}
		scan->full = true;
		return;
	}
	memcpy(id, file, id_length);
	id[id_length] = '\0';
	char path[PATH_MAX];
	int n = snprintf(path, sizeof path, "%s/%s", dir, file);
	if (n > 0 && (size_t)n < sizeof path && first_seen(scan, id)) {
		read_entry(scan, path, id);
	}
}

static void scan_dir(struct scan *scan, const char *data_dir, size_t length) {
	char dir[PATH_MAX];
	int n = snprintf(dir, sizeof dir, "%.*s/wayland-sessions", (int)length,
		data_dir);
	if (n < 0 || (size_t)n >= sizeof dir) {
		return;
	}
	DIR *d = opendir(dir);
	if (!d) {
		log_debug("no sessions in %s: %m", dir);
		return;
	}
	for (struct dirent *e = readdir(d); e; e = readdir(d)) {
		add(scan, dir, e->d_name);
	}
	closedir(d);
}

static int by_name(const void *a, const void *b) {
	const struct session *x = a;
	const struct session *y = b;
	int order = strcasecmp(x->entry.name, y->entry.name);
	return order ? order : strcmp(x->id, y->id);
}

// the one session is the command, named after its program
static void fall_back(struct sessions *sessions, const char *command) {
	struct command split;
	if (!exec_split(command, strlen(command), &split) || split.count == 0) {
		return;
	}
	struct session *session = &sessions->list[0];
	*session = (struct session){0};
	const char *program = strrchr(split.argv[0], '/');
	program = program ? program + 1 : split.argv[0];
	size_t length = utf8_line(program, strlen(program), session->entry.name,
		sizeof session->entry.name - 1);
	session->entry.name[length] = '\0';
	snprintf(
		session->entry.exec, sizeof session->entry.exec, "%s", command);
	sessions->count = 1;
	sessions->fallback = true;
}

static void add_console(struct sessions *sessions) {
	sessions->list[sessions->count++] = (struct session){
		.id = SESSIONS_CONSOLE_ID,
		.entry = {.name = "Console"},
		.console = true,
	};
}

// by file name, else by the name the menu shows
static bool find(
	const struct sessions *sessions, const char *name, size_t *index) {
	for (int pass = 0; name[0] && pass < 2; pass++) {
		for (size_t i = 0; i < sessions->count; i++) {
			const struct session *s = &sessions->list[i];
			if (strcmp(pass == 0 ? s->id : s->entry.name, name) ==
				0) {
				*index = i;
				return true;
			}
		}
	}
	return false;
}

static bool choose(struct sessions *sessions, const char *preferred) {
	if (!preferred[0] || find(sessions, preferred, &sessions->preferred)) {
		sessions->chosen = sessions->preferred;
		return true;
	}
	log_warn("session.default \"%s\" is not among the sessions found",
		preferred);
	return false;
}

bool sessions_load(struct sessions *sessions, const char *data_dirs,
	const char *command, const char *preferred, bool console) {
	*sessions = (struct sessions){0};
	struct scan scan = {.sessions = sessions};
	// the XDG base directory default
	const char *dirs = data_dirs && data_dirs[0]
				   ? data_dirs
				   : "/usr/local/share:/usr/share";
	for (const char *at = dirs; at;) {
		const char *colon = strchr(at, ':');
		size_t length = colon ? (size_t)(colon - at) : strlen(at);
		// relative entries are invalid in $XDG_DATA_DIRS
		if (at[0] == '/') {
			scan_dir(&scan, at, length);
		}
		at = colon ? colon + 1 : NULL;
	}
	qsort(sessions->list, sessions->count, sizeof sessions->list[0],
		by_name);
	for (size_t i = 0; i < sessions->count; i++) {
		log_debug("session %s: %s", sessions->list[i].id,
			sessions->list[i].entry.name);
	}
	if (sessions->count > 0) {
		log_info("found %zu sessions", sessions->count);
	} else {
		fall_back(sessions, command);
		if (sessions->fallback) {
			log_warn("no session files found; using "
				 "session.command");
		} else {
			log_warn("no session files found and session.command "
				 "is empty; only the console can start");
		}
	}
	if (console || sessions->count == 0) {
		add_console(sessions);
	}
	return choose(sessions, preferred);
}

bool sessions_sample(struct sessions *sessions,
	const char (*names)[ENTRY_TEXT_SIZE], size_t count,
	const char *preferred, bool console) {
	*sessions = (struct sessions){0};
	for (size_t i = 0; i < count && i < SESSIONS_MAX; i++) {
		struct session *session = &sessions->list[sessions->count++];
		memcpy(session->id, names[i], sizeof session->id);
		memcpy(session->entry.name, names[i],
			sizeof session->entry.name);
	}
	if (console || sessions->count == 0) {
		add_console(sessions);
	}
	return choose(sessions, preferred);
}

void sessions_remembered(struct sessions *sessions, const char *id) {
	if (!id || !find(sessions, id, &sessions->chosen)) {
		sessions->chosen = sessions->preferred;
	}
}

const struct session *sessions_chosen(const struct sessions *sessions) {
	return sessions->count > 0 ? &sessions->list[sessions->chosen] : NULL;
}

// passwd(5): an empty shell is sh; greetd fails a login it cannot look up
static bool console_command(const char *login, struct command *command) {
	const struct passwd *account = getpwnam(login);
	const char *shell = account && account->pw_shell && account->pw_shell[0]
				    ? account->pw_shell
				    : "sh";
	*command = (struct command){.count = 1};
	int n = snprintf(command->bytes, sizeof command->bytes, "%s", shell);
	command->argv[0] = command->bytes;
	return n > 0 && (size_t)n < sizeof command->bytes;
}

bool sessions_command(const struct session *session, const char *login,
	struct command *command) {
	if (session->console) {
		return console_command(login, command);
	}
	return exec_split(
		session->entry.exec, strlen(session->entry.exec), command);
}
