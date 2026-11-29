#ifndef SWEETER_ACCOUNTS_AVATAR_H
#define SWEETER_ACCOUNTS_AVATAR_H

#include <cairo.h>
#include <limits.h>
#include <stdbool.h>

#include "app/worker.h"

enum {
	// --preview-avatar, else AccountsService, then accounts.avatar_dir
	AVATAR_SOURCES = 3,
	AVATAR_IMAGE_SIZE = 512,
	AVATAR_ERROR_SIZE = 256,
};

// one login's picture, loaded on the worker
struct avatar {
	struct worker_job job;
	// NULL loads in the foreground, as the preview does
	struct worker *worker;
	const char *dir;
	// the one picture tried for every login, or NULL
	const char *file;
	// the login whose picture shows, or will once loaded
	char login[LOGIN_NAME_MAX];
	// the job is with the worker, which owns everything below until then
	bool busy;
	char loading[LOGIN_NAME_MAX];
	char paths[AVATAR_SOURCES][PATH_MAX];
	char errors[AVATAR_SOURCES][AVATAR_ERROR_SIZE];
	int source;
	cairo_surface_t *made;
	cairo_surface_t *image;
	unsigned generation;
};

// dir and file must outlive the avatar
void avatar_init(struct avatar *avatar, const char *dir, struct worker *worker);

// main thread: shows login's picture once loaded, none for an empty login;
// true when what shows changed now
bool avatar_show(struct avatar *avatar, const char *login);

// main thread, when the worker hands the job back; true when what shows
// changed
bool avatar_collect(struct avatar *avatar);

// after the worker has stopped
void avatar_finish(struct avatar *avatar);

#endif
