sweetgreet(1)

# NAME

sweetgreet - graphical greeter for greetd

# SYNOPSIS

*sweetgreet* [_options_]

*sweetgreet* *--preview* _FILE_
	Draw the screen to a PNG at _FILE_ through the same layout and drawing
	code, without a compositor or greetd, then exit.

*--size* _W_x_H_
	The output size in pixels for *--preview*. Default _1920x1080_.

*--scale* _S_
	The output scale for *--preview*, such as _1.5_. Default _1_.

*--check* [_options_]

# DESCRIPTION

*sweetgreet* is a login screen for *greetd*(1). greetd runs it inside a
Wayland compositor, for example _cage -s -- sweetgreet_.

This version opens a fullscreen window in *background.color* and shows the
clock, the date and an empty card where the login will go; the login itself
is still typed blind. When *accounts.default* is empty,
the first line typed and Enter is the login name. Then each prompt greetd
sends takes the next line and Enter. Escape at a prompt cancels it and starts
over, and goes back to the login name when it was typed. After greetd accepts
the session, *sweetgreet* exits and greetd starts *session.command*.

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

*--user* _LOGIN_
	Same as *--set accounts.default=*_LOGIN_.

*--check*
	Report problems with the configuration, the flags and *GREETD_SOCK*,
	then exit. Exits 1 if the configuration file or a flag was refused, or
	if *GREETD_SOCK* is set but is not a socket. An unset *GREETD_SOCK* is
	fine: greetd sets it only for the greeter.

*-h*, *--help*
	Print help and exit.

*-v*, *--version*
	Print the version and exit.

# SIGNALS

*SIGTERM*, *SIGINT*
	Exit with status 0.

*SIGHUP*
	Logged and ignored.

# EXIT STATUS

0 after greetd accepted the session, after writing a *--preview*, after *SIGTERM* or *SIGINT*, or when
*--check* found no problems. A missing or lost greetd connection never ends
the greeter: it stays up and logs the error, since greetd itself fails when
its greeter exits without a session. Non-zero
when the Wayland connection fails or is lost, the compositor lacks a required
global, or *--check* found a problem.

# ENVIRONMENT

*SWEETGREET_LOG*
	_error_, _warn_, _info_ or _debug_. Default _info_. Logs go to standard
	error; _debug_ also prints every configuration key after flags.

*WAYLAND_DISPLAY*
	The compositor to connect to.

*GREETD_SOCK*
	The greetd socket, set by greetd. Without it nobody can log in.

# FILES

_/etc/sweetgreet/config.toml_
	The configuration file; see *sweetgreet*(5).

# SEE ALSO

*sweetgreet*(5), *greetd*(1)
