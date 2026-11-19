#include "app/app.h"

#include <errno.h>
#include <poll.h>
#include <stdlib.h>
#include <unistd.h>
#include <wayland-client.h>

#include "app/signals.h"
#include "greetd/conversation.h"
#include "input/input.h"
#include "log.h"
#include "render/text.h"
#include "ui/clock.h"
#include "ui/ui.h"
#include "wayland/display.h"
#include "wayland/window.h"

enum {
	FD_WAYLAND,
	FD_SIGNAL,
	FD_REPEAT,
	FD_GREETD,
	FD_CLOCK,
	FD_COUNT,
};

struct app {
	struct display display;
	struct window window;
	struct input input;
	struct conversation conversation;
	struct clock clock;
	struct ui_content content;
	const struct timespec *start;
	bool shown;
	bool ui_shown;
	int signal_fd;
};

static double elapsed_ms(const struct timespec *start) {
	struct timespec now = {0};
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (double)(now.tv_sec - start->tv_sec) * 1e3 +
	       (double)(now.tv_nsec - start->tv_nsec) / 1e6;
}

// drawing from the loop makes a burst of events cost one frame; fonts and
// greetd come only once the first frame is out
static void render(struct app *app) {
	if (window_render(&app->window) && !app->shown) {
		wl_display_flush(app->display.wl);
		log_info("first frame in %.1f ms", elapsed_ms(app->start));
		app->shown = true;
		text_prepare();
		conversation_connect(&app->conversation, getenv("GREETD_SOCK"));
	}
	if (window_render_ui(&app->window, &app->content) && !app->ui_shown) {
		log_info("first UI frame in %.1f ms", elapsed_ms(app->start));
		app->ui_shown = true;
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
	struct conversation *conversation = &app->conversation;
	struct pollfd fds[FD_COUNT] = {
		[FD_WAYLAND] = {.fd = wl_display_get_fd(wl)},
		[FD_SIGNAL] = {.fd = app->signal_fd, .events = POLLIN},
		[FD_REPEAT] = {.fd = app->input.repeat_fd, .events = POLLIN},
		[FD_CLOCK] = {.fd = app->clock.fd, .events = POLLIN},
	};

	for (;;) {
		while (wl_display_prepare_read(wl) != 0) {
			if (wl_display_dispatch_pending(wl) < 0) {
				goto lost;
			}
		}
		render(app);
		// a negative fd is skipped, so a lost greetd stays out of poll
		fds[FD_GREETD].fd = conversation->socket.fd;
		fds[FD_GREETD].events = conversation_events(conversation);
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
		if (fds[FD_REPEAT].revents & POLLIN) {
			input_repeat(&app->input);
		}
		if ((fds[FD_CLOCK].revents & POLLIN) &&
			clock_update(&app->clock)) {
			window_mark_dirty(&app->window, UI_CLOCK);
		}
		if (fds[FD_GREETD].revents) {
			conversation_ready(
				conversation, fds[FD_GREETD].revents);
		}
		// greetd starts the session once we are gone
		if (conversation->state == CONVERSATION_STARTED) {
			return EXIT_SUCCESS;
		}
	}

lost:
	display_log_lost(&app->display);
	return EXIT_FAILURE;
}

int app_run(const struct config *config, const struct timespec *start) {
	struct app app = {
		.input = {.repeat_fd = -1},
		.clock = {.fd = -1},
		.content = {.config = config},
		.start = start,
		.signal_fd = -1,
	};
	conversation_init(&app.conversation, config->accounts.default_user,
		config->session.command);
	ui_content_start(&app.content, &app.clock);
	int status = EXIT_FAILURE;
	if (signals_open(&app.signal_fd) &&
		input_init(&app.input, &app.conversation) &&
		display_connect(&app.display, &app.input) &&
		window_create(
			&app.window, &app.display, config->background.color)) {
		status = run(&app);
	}
	window_destroy(&app.window);
	display_disconnect(&app.display);
	input_finish(&app.input);
	conversation_finish(&app.conversation);
	clock_stop(&app.clock);
	if (app.signal_fd >= 0) {
		close(app.signal_fd);
	}
	return status;
}
