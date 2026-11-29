#include "config/args.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "log.h"
#include "net/wifi.h"
#include "utf8.h"
#include "wayland/scale.h"

const char args_usage[] =
	"Sweeter - a greeter for greetd\n"
	"\n"
	"Usage: sweeter [OPTIONS]\n"
	"\n"
	"Options:\n"
	"  --config PATH     Read the config from PATH instead of\n"
	"                    " CONFIG_PATH_DEFAULT "\n"
	"  --no-config       Ignore the config file\n"
	"  --set KEY=VALUE   Set any config key, e.g. "
	"background.color=#000000\n"
	"  --color HEX       Same as --set background.color=HEX\n"
	"  --image PATH      Same as --set background.image.path=PATH\n"
	"  --dim PERCENT     Same as --set background.image.dim=PERCENT\n"
	"  --blur PIXELS     Same as --set background.image.blur=PIXELS\n"
	"  --user LOGIN      Same as --set accounts.default=LOGIN\n"
	"  --session NAME    Same as --set session.default=NAME\n"
	"  --output NAME     Same as --set output.main=NAME\n"
	"  --zoom PERCENT    Same as --set output.zoom=PERCENT\n"
	"  --check           Report problems with the config, then exit\n"
	"  --preview FILE    Draw the screen to a PNG instead of running\n"
	"  --size WxH        Output size in pixels for --preview "
	"(default 1920x1080)\n"
	"  --scale S         Output scale for --preview (default 1)\n"
	"  --preview-state STATE\n"
	"                    What --preview shows: idle, typing, revealed,\n"
	"                    visible, checking, failed, caps, info, error,\n"
	"                    offline, menu, users, power or confirm\n"
	"                    (default idle)\n"
	"  --preview-battery PERCENT[,charging]\n"
	"                    A sample battery for --preview, or none\n"
	"  --preview-wifi ARCS\n"
	"                    A sample Wi-Fi for --preview: 0 to 3 lit arcs,\n"
	"                    0 meaning not connected, or none\n"
	"  --preview-sessions NAME[,NAME...]\n"
	"                    Sample sessions for --preview's menu, in order\n"
	"  --preview-avatar FILE\n"
	"                    The avatar picture for --preview's user\n"
	"  -h, --help        Print help\n"
	"  -v, --version     Print version\n";

const char *const preview_state_names[PREVIEW_STATES] = {"idle", "typing",
	"revealed", "visible", "checking", "failed", "caps", "info", "error",
	"offline", "menu", "users", "power", "confirm"};

struct alias {
	const char *flag;
	const char *key;
};

static const struct alias aliases[] = {
	{"--color", "background.color"},
	{"--image", "background.image.path"},
	{"--dim", "background.image.dim"},
	{"--blur", "background.image.blur"},
	{"--user", "accounts.default"},
	{"--session", "session.default"},
	{"--output", "output.main"},
	{"--zoom", "output.zoom"},
};

static bool is(const char *arg, const char *short_name, const char *name) {
	return strcmp(arg, short_name) == 0 || strcmp(arg, name) == 0;
}

static const struct alias *find_alias(const char *flag) {
	for (size_t i = 0; i < sizeof aliases / sizeof aliases[0]; i++) {
		if (strcmp(flag, aliases[i].flag) == 0) {
			return &aliases[i];
		}
	}
	return NULL;
}

static void add(struct args *args, const char *flag, const char *key,
	size_t key_length, const char *value) {
	if (args->override_count == ARGS_OVERRIDE_MAX) {
		log_error("%s: more than %d config flags; ignoring it", flag,
			ARGS_OVERRIDE_MAX);
		args->ok = false;
		return;
	}
	args->overrides[args->override_count++] = (struct config_override){
		.flag = flag,
		.key = key,
		.key_length = key_length,
		.value = value,
	};
}

// digits only, so no sign or space gets through strtol
static bool parse_whole(
	const char *text, long min, long max, const char **rest, int32_t *out) {
	if (*text < '0' || *text > '9') {
		return false;
	}
	char *stop = NULL;
	errno = 0;
	long value = strtol(text, &stop, 10);
	if (errno != 0 || value < min || value > max) {
		return false;
	}
	*out = (int32_t)value;
	*rest = stop;
	return true;
}

static void parse_size(struct args *args, const char *flag, const char *text) {
	int32_t width = 0;
	int32_t height = 0;
	const char *rest = text;
	if (!parse_whole(text, 1, ARGS_PREVIEW_SIZE_MAX, &rest, &width) ||
		*rest != 'x' ||
		!parse_whole(
			rest + 1, 1, ARGS_PREVIEW_SIZE_MAX, &rest, &height) ||
		*rest != '\0') {
		log_error("%s: expected WxH, each 1 to %d; ignoring it", flag,
			ARGS_PREVIEW_SIZE_MAX);
		args->ok = false;
		return;
	}
	args->preview.width = width;
	args->preview.height = height;
}

static void parse_scale(struct args *args, const char *flag, const char *text) {
	char *stop = NULL;
	errno = 0;
	double value = strtod(text, &stop);
	double scaled = value * (double)SCALE_DENOMINATOR;
	// a scale that rounds to 0/120 is no scale at all
	if (errno != 0 || stop == text || *stop != '\0' ||
		!(scaled >= 0.5 && scaled <= (double)SCALE_MAX)) {
		log_error("%s: expected a number above 0 and at most %d; "
			  "ignoring it",
			flag, SCALE_MAX / SCALE_DENOMINATOR);
		args->ok = false;
		return;
	}
	args->preview.scale = (uint32_t)(scaled + 0.5);
}

static void parse_state(struct args *args, const char *flag, const char *text) {
	for (int i = 0; i < PREVIEW_STATES; i++) {
		if (strcmp(text, preview_state_names[i]) == 0) {
			args->preview.state = (enum preview_state)i;
			return;
		}
	}
	log_error("%s: expected a state --help lists; ignoring it", flag);
	args->ok = false;
}

static void parse_battery(
	struct args *args, const char *flag, const char *text) {
	int32_t percent = PREVIEW_STATUS_NONE;
	const char *rest = "";
	if (strcmp(text, "none") == 0 ||
		(parse_whole(text, 0, 100, &rest, &percent) &&
			(!*rest || strcmp(rest, ",charging") == 0))) {
		args->preview.battery = percent;
		args->preview.charging = *rest != '\0';
		return;
	}
	log_error("%s: expected 0 to 100, optionally with ,charging, or "
		  "none; ignoring it",
		flag);
	args->ok = false;
}

static void parse_wifi(struct args *args, const char *flag, const char *text) {
	int32_t arcs = PREVIEW_STATUS_NONE;
	const char *rest = "";
	if (strcmp(text, "none") == 0 ||
		(parse_whole(text, 0, WIFI_BARS, &rest, &arcs) && !*rest)) {
		args->preview.wifi = arcs;
		return;
	}
	log_error("%s: expected 0 to %d or none; ignoring it", flag, WIFI_BARS);
	args->ok = false;
}

static void parse_sessions(
	struct args *args, const char *flag, const char *text) {
	char names[SESSIONS_MAX][ENTRY_TEXT_SIZE];
	size_t count = 0;
	for (const char *at = text;; count++) {
		const char *comma = strchr(at, ',');
		size_t length = comma ? (size_t)(comma - at) : strlen(at);
		while (length > 0 && *at == ' ') {
			at++;
			length--;
		}
		while (length > 0 && at[length - 1] == ' ') {
			length--;
		}
		if (count == SESSIONS_MAX ||
			!utf8_copy_plain(names[count], sizeof names[count], at,
				length)) {
			log_error("%s: expected 1 to %d names, separated by "
				  "commas; ignoring it",
				flag, SESSIONS_MAX);
			args->ok = false;
			return;
		}
		if (!comma) {
			break;
		}
		at = comma + 1;
	}
	memcpy(args->preview.session_names, names, sizeof names);
	args->preview.session_count = count + 1;
}

static void set(struct args *args, const char *flag, const char *value) {
	const char *equals = strchr(value, '=');
	if (!equals || equals == value) {
		log_error("%s: expected KEY=VALUE; ignoring it", flag);
		args->ok = false;
		return;
	}
	add(args, flag, value, (size_t)(equals - value), equals + 1);
}

// flag is one that takes_value accepts
static void parse_valued(
	struct args *args, const char *flag, const char *value) {
	if (strcmp(flag, "--config") == 0) {
		args->config_path = value;
	} else if (strcmp(flag, "--preview") == 0) {
		args->preview.path = value;
	} else if (strcmp(flag, "--size") == 0) {
		parse_size(args, flag, value);
	} else if (strcmp(flag, "--scale") == 0) {
		parse_scale(args, flag, value);
	} else if (strcmp(flag, "--preview-state") == 0) {
		parse_state(args, flag, value);
	} else if (strcmp(flag, "--preview-battery") == 0) {
		parse_battery(args, flag, value);
	} else if (strcmp(flag, "--preview-wifi") == 0) {
		parse_wifi(args, flag, value);
	} else if (strcmp(flag, "--preview-sessions") == 0) {
		parse_sessions(args, flag, value);
	} else if (strcmp(flag, "--preview-avatar") == 0) {
		args->preview.avatar = value;
	} else if (strcmp(flag, "--set") == 0) {
		set(args, flag, value);
	} else {
		const char *key = find_alias(flag)->key;
		add(args, flag, key, strlen(key), value);
	}
}

static bool takes_value(const char *flag) {
	static const char *const flags[] = {"--config", "--set", "--preview",
		"--size", "--scale", "--preview-state", "--preview-battery",
		"--preview-wifi", "--preview-sessions", "--preview-avatar"};
	for (size_t i = 0; i < sizeof flags / sizeof flags[0]; i++) {
		if (strcmp(flag, flags[i]) == 0) {
			return true;
		}
	}
	return find_alias(flag) != NULL;
}

void args_parse(struct args *args, int argc, char **argv) {
	*args = (struct args){
		.action = ARGS_RUN,
		.ok = true,
		.preview = {.width = 1920,
			.height = 1080,
			.scale = SCALE_DENOMINATOR,
			.battery = PREVIEW_STATUS_OWN,
			.wifi = PREVIEW_STATUS_OWN},
	};
	bool check = false;
	for (int i = 1; i < argc; i++) {
		const char *arg = argv[i];
		if (is(arg, "-h", "--help")) {
			args->action = ARGS_HELP;
			return;
		}
		if (is(arg, "-v", "--version")) {
			args->action = ARGS_VERSION;
			return;
		}
		if (strcmp(arg, "--check") == 0) {
			check = true;
		} else if (strcmp(arg, "--no-config") == 0) {
			args->no_config = true;
		} else if (!takes_value(arg)) {
			// a bad flag must never cost the login screen
			log_error("ignoring unknown argument \"%s\"", arg);
			args->ok = false;
		} else if (i + 1 == argc) {
			log_error("%s: missing its value; ignoring it", arg);
			args->ok = false;
		} else {
			parse_valued(args, arg, argv[++i]);
		}
	}
	if (check) {
		args->action = ARGS_CHECK;
	} else if (args->preview.path) {
		args->action = ARGS_PREVIEW;
	}
}
