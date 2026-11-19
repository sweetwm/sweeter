#include "config/args.h"

#include <string.h>

#include "log.h"

const char args_usage[] =
	"Sweetgreet - a greeter for greetd\n"
	"\n"
	"Usage: sweetgreet [OPTIONS]\n"
	"\n"
	"Options:\n"
	"  --config PATH     Read the config from PATH instead of\n"
	"                    " CONFIG_PATH_DEFAULT "\n"
	"  --no-config       Ignore the config file\n"
	"  --set KEY=VALUE   Set any config key, e.g. "
	"background.color=#000000\n"
	"  --color HEX       Same as --set background.color=HEX\n"
	"  --user LOGIN      Same as --set accounts.default=LOGIN\n"
	"  --check           Report problems with the config, then exit\n"
	"  -h, --help        Print help\n"
	"  -v, --version     Print version\n";

struct alias {
	const char *flag;
	const char *key;
};

static const struct alias aliases[] = {
	{"--color", "background.color"},
	{"--user", "accounts.default"},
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
	} else if (strcmp(flag, "--set") == 0) {
		set(args, flag, value);
	} else {
		const char *key = find_alias(flag)->key;
		add(args, flag, key, strlen(key), value);
	}
}

static bool takes_value(const char *flag) {
	return strcmp(flag, "--config") == 0 || strcmp(flag, "--set") == 0 ||
	       find_alias(flag);
}

void args_parse(struct args *args, int argc, char **argv) {
	*args = (struct args){.action = ARGS_RUN, .ok = true};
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
	}
}
