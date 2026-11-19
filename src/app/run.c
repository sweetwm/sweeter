#include "app/app.h"

#include <errno.h>
#include <poll.h>
#include <stdlib.h>
#include <unistd.h>
#include <wayland-client.h>

#include "app/signals.h"
#include "log.h"
#include "wayland/display.h"
#include "wayland/window.h"

enum {
	FD_WAYLAND,
	FD_SIGNAL,
	FD_COUNT,
};

struct app {
	struct display display;
	struct window window;
	const struct timespec *start;
	bool shown;
	int signal_fd;
};

static double elapsed_ms(const struct timespec *start) {
	struct timespec now = {0};
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (double)(now.tv_sec - start->tv_sec) * 1e3 +
	       (double)(now.tv_nsec - start->tv_nsec) / 1e6;
}

// drawing from the loop makes a burst of events cost one frame
static void render(struct app *app) {
	if (window_render(&app->window) && !app->shown) {
		log_info("first frame in %.1f ms", elapsed_ms(app->start));
		app->shown = true;
	}
}

// a full socket waits for POLLOUT; false when the connection is gone
static bool flush(struct wl_display *wl, short *events) {
	*events = POLLIN;
	if (wl_display_flush(wl) < 0) {
		if (errno != EAGAIN) {
			return false;
		}
		*events |= POLLOUT;
	}
	return true;
}

// reads what the compositor sent before it closed, such as a protocol error
static void read_last_error(struct wl_display *wl) {
	int error = errno;
	if (error != EPIPE) {
		wl_display_cancel_read(wl);
	} else if (wl_display_read_events(wl) == 0) {
		(void)wl_display_dispatch_pending(wl);
	}
	errno = error;
}

static int run(struct app *app) {
	struct wl_display *wl = app->display.wl;
	struct pollfd fds[FD_COUNT] = {
		[FD_WAYLAND] = {.fd = wl_display_get_fd(wl)},
		[FD_SIGNAL] = {.fd = app->signal_fd, .events = POLLIN},
	};

	for (;;) {
		while (wl_display_prepare_read(wl) != 0) {
			if (wl_display_dispatch_pending(wl) < 0) {
				goto lost;
			}
		}
		render(app);
		if (!flush(wl, &fds[FD_WAYLAND].events)) {
			read_last_error(wl);
			goto lost;
		}

		if (poll(fds, FD_COUNT, -1) < 0) {
			wl_display_cancel_read(wl);
			if (errno == EINTR) {
				continue;
			}
			log_error("poll failed: %m");
			return EXIT_FAILURE;
		}

		if (fds[FD_WAYLAND].revents & (POLLIN | POLLERR | POLLHUP)) {
			if (wl_display_read_events(wl) < 0) {
				goto lost;
			}
		} else {
			wl_display_cancel_read(wl);
		}
		if (wl_display_dispatch_pending(wl) < 0) {
			goto lost;
		}

		if ((fds[FD_SIGNAL].revents & POLLIN) &&
			!signals_read(app->signal_fd)) {
			return EXIT_SUCCESS;
		}
	}

lost:
	display_log_lost(&app->display);
	return EXIT_FAILURE;
}

int app_run(const struct config *config, const struct timespec *start) {
	struct app app = {
		.start = start,
		.signal_fd = -1,
	};
	int status = EXIT_FAILURE;
	if (signals_open(&app.signal_fd) && display_connect(&app.display) &&
		window_create(
			&app.window, &app.display, config->background.color)) {
		status = run(&app);
	}
	window_destroy(&app.window);
	display_disconnect(&app.display);
	if (app.signal_fd >= 0) {
		close(app.signal_fd);
	}
	return status;
}
