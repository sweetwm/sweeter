#include "accounts/avatar.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fs/file.h"
#include "image/image.h"
#include "log.h"

// a typed login is untrusted, and must not walk out of the directories
static bool safe_name(const char *login) {
	return login[0] && login[0] != '.' && !strchr(login, '/');
}

static void join(char path[PATH_MAX], const char *dir, const char *login) {
	int length = snprintf(path, PATH_MAX, "%s/%s", dir, login);
	if (length < 0 || length >= PATH_MAX) {
		path[0] = '\0';
	}
}

// the centre square, at most AVATAR_IMAGE_SIZE wide
static cairo_surface_t *square(cairo_surface_t *image) {
	int width = cairo_image_surface_get_width(image);
	int height = cairo_image_surface_get_height(image);
	int side = width < height ? width : height;
	int size = side < AVATAR_IMAGE_SIZE ? side : AVATAR_IMAGE_SIZE;
	cairo_surface_t *out =
		cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size, size);
	cairo_t *cr = cairo_create(out);
	cairo_scale(cr, (double)size / side, (double)size / side);
	cairo_set_source_surface(
		cr, image, (side - width) / 2.0, (side - height) / 2.0);
	cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);
	cairo_paint(cr);
	cairo_status_t status = cairo_status(cr);
	cairo_destroy(cr);
	if (status != CAIRO_STATUS_SUCCESS) {
		cairo_surface_destroy(out);
		return NULL;
	}
	return out;
}

static enum file_result load_source(struct avatar *avatar, int i) {
	char *error = avatar->errors[i];
	char *data = NULL;
	size_t length = 0;
	enum file_result result = file_read(avatar->paths[i], IMAGE_FILE_MAX,
		&data, &length, error, AVATAR_ERROR_SIZE);
	if (result == FILE_OK) {
		cairo_surface_t *image =
			image_decode_side((unsigned char *)data, length,
				AVATAR_IMAGE_SIZE, error, AVATAR_ERROR_SIZE);
		avatar->made = image ? square(image) : NULL;
		if (image && !avatar->made) {
			snprintf(
				error, AVATAR_ERROR_SIZE, "failed to scale it");
		}
		cairo_surface_destroy(image);
		result = avatar->made ? FILE_OK : FILE_FAILED;
	}
	// a login without a picture is normal, a given file that is gone is not
	if (result == FILE_MISSING && i == 0) {
		snprintf(error, AVATAR_ERROR_SIZE, "no such file");
	}
	free(data);
	return result;
}

// the worker's side, which never logs: the first source that loads wins
static void run(struct worker_job *job) {
	struct avatar *avatar = (struct avatar *)job;
	for (int i = 0; i < AVATAR_SOURCES; i++) {
		if (avatar->paths[i][0] && load_source(avatar, i) == FILE_OK) {
			avatar->source = i;
			return;
		}
	}
}

// the paths hold the login, which may be typed, so they are never logged
static const char *const sources[AVATAR_SOURCES] = {
	"--preview-avatar",
	"the AccountsService icon",
	"accounts.avatar_dir",
};

static void finish(struct avatar *avatar) {
	for (int i = 0; i < AVATAR_SOURCES; i++) {
		if (avatar->errors[i][0]) {
			log_warn("avatar from %s: %s; showing initials",
				sources[i], avatar->errors[i]);
		}
	}
	if (avatar->made) {
		log_info("avatar from %s", sources[avatar->source]);
	}
}

// true when a picture was taken at once
static bool load(struct avatar *avatar) {
	memcpy(avatar->loading, avatar->login, sizeof avatar->loading);
	memset(avatar->paths, 0, sizeof avatar->paths);
	memset(avatar->errors, 0, sizeof avatar->errors);
	if (!safe_name(avatar->login)) {
		return false;
	}
	if (avatar->file) {
		int length = snprintf(
			avatar->paths[0], PATH_MAX, "%s", avatar->file);
		if (length < 0 || length >= PATH_MAX) {
			avatar->paths[0][0] = '\0';
			snprintf(avatar->errors[0], AVATAR_ERROR_SIZE,
				"path too long");
		}
	} else {
		join(avatar->paths[1], "/var/lib/AccountsService/icons",
			avatar->login);
		if (avatar->dir[0]) {
			join(avatar->paths[2], avatar->dir, avatar->login);
		}
	}
	if (avatar->worker && avatar->worker->fd >= 0) {
		avatar->busy = true;
		worker_submit(avatar->worker, &avatar->job);
		return false;
	}
	// no worker thread at all means initials, not a decode on the loop
	if (avatar->worker) {
		return false;
	}
	run(&avatar->job);
	finish(avatar);
	avatar->image = avatar->made;
	avatar->made = NULL;
	avatar->generation++;
	return avatar->image != NULL;
}

void avatar_init(
	struct avatar *avatar, const char *dir, struct worker *worker) {
	*avatar = (struct avatar){
		.job = {.run = run},
		.worker = worker,
		.dir = dir,
	};
}

bool avatar_show(struct avatar *avatar, const char *login) {
	if (strcmp(login, avatar->login) == 0) {
		return false;
	}
	snprintf(avatar->login, sizeof avatar->login, "%s", login);
	bool changed = avatar->image != NULL;
	cairo_surface_destroy(avatar->image);
	avatar->image = NULL;
	avatar->generation++;
	// a job in flight comes back first, then the new login loads
	if (!avatar->busy) {
		changed |= load(avatar);
	}
	return changed;
}

bool avatar_collect(struct avatar *avatar) {
	avatar->busy = false;
	finish(avatar);
	if (strcmp(avatar->loading, avatar->login) != 0) {
		cairo_surface_destroy(avatar->made);
		avatar->made = NULL;
		return load(avatar);
	}
	avatar->image = avatar->made;
	avatar->made = NULL;
	avatar->generation++;
	return avatar->image != NULL;
}

void avatar_finish(struct avatar *avatar) {
	cairo_surface_destroy(avatar->made);
	cairo_surface_destroy(avatar->image);
	avatar->made = NULL;
	avatar->image = NULL;
}
