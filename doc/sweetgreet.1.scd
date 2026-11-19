sweetgreet(1)

# NAME

sweetgreet - graphical greeter for greetd

# SYNOPSIS

*sweetgreet* [_options_]

*sweetgreet* *--check* [_options_]

# DESCRIPTION

*sweetgreet* is a login screen for *greetd*(1). greetd runs it inside a
Wayland compositor, for example _cage -s -- sweetgreet_.

This version reads its configuration and exits. The login screen is not
written yet.

# OPTIONS

Flags override the configuration file for one run. A bad or unknown flag is
logged and ignored; it never stops the greeter from starting.

*--config* _PATH_
	Read the configuration from _PATH_ instead of
	_/etc/sweetgreet/config.toml_.

*--no-config*
	Ignore the configuration file and use the built-in defaults.

*--set* _KEY_=_VALUE_
	Set any key of *sweetgreet*(5), for example
	*--set background.color=#000000*.

*--color* _HEX_
	Same as *--set background.color=*_HEX_.

*--check*
	Report problems with the configuration and the flags, then exit. Exits
	1 if the configuration file or a flag was refused.

*-h*, *--help*
	Print help and exit.

*-v*, *--version*
	Print the version and exit.

# ENVIRONMENT

*SWEETGREET_LOG*
	_error_, _warn_, _info_ or _debug_. Default _info_. Logs go to standard
	error; _debug_ also prints every configuration key after flags.

# FILES

_/etc/sweetgreet/config.toml_
	The configuration file; see *sweetgreet*(5).

# SEE ALSO

*sweetgreet*(5), *greetd*(1)
