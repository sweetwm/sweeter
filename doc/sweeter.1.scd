sweeter(1)

# NAME

sweeter - graphical greeter for greetd

# SYNOPSIS

*sweeter* [_options_]

*sweeter* *--preview* _FILE_ [_options_]

*sweeter* *--check* [_options_]

# DESCRIPTION

*sweeter* is a login screen for *greetd*(1), run inside a Wayland compositor:
_cage -s -- sweeter_. It logs to standard error; put
_systemd-cat -t sweeter_ before it to log to the journal.

Pick a user, type the password and press Enter. greetd hears nothing until
then, so switching users or pressing Escape never counts as a failed login.
Once greetd accepts, *sweeter* exits and greetd starts the chosen session.

# SESSIONS

Sessions are the desktop entries in _wayland-sessions/_ under each
*XDG_DATA_DIRS* directory. Hidden entries, and those whose *TryExec* is
missing, are skipped. With none, *session.command* is used. Console, last,
starts the login's shell on the text console.

# USERS

The switcher lists users with a uid between *UID_MIN* and *UID_MAX* of
_/etc/login.defs_, or in systemd-homed's range, and a login shell. Anyone else can use Other user. The last
login and each user's last session are remembered.

The picture is _/var/lib/AccountsService/icons/LOGIN_ or
*accounts.avatar_dir*/_LOGIN_, else the name's first letter.

# POWER

Suspend runs at once. Reboot and shut down need a second press within 4
seconds. A button whose command is empty or missing is hidden.

# KEYBOARD

Tab and Shift+Tab move between the field, the session selector, the user
switcher and the power buttons; arrow keys and Enter work inside each.
Escape closes a menu, cancels a login in progress, or clears the field.
Ctrl+U and Ctrl+Backspace clear the field.

The layout is the compositor's. Under cage set it in greetd's command:
_env XKB_DEFAULT_LAYOUT=de cage -s -- sweeter_.

# OPTIONS

Flags override the configuration file for one run. A bad flag is logged and
ignored.

*--config* _PATH_
	Read _PATH_ instead of _/etc/sweeter/config.toml_.

*--no-config*
	Use the built-in defaults.

*--set* _KEY_=_VALUE_
	Set any key of *sweeter*(5), such as *--set background.color=#000000*.

*--color* _HEX_, *--image* _PATH_, *--dim* _PERCENT_, *--blur* _PIXELS_
	Set *background.color*, *background.image.path*, *.dim* and *.blur*.

*--user* _LOGIN_, *--session* _NAME_, *--output* _NAME_
	Set *accounts.default*, *session.default* and *output.main*.

*--zoom* _PERCENT_
	Set *output.zoom*.

*--check*
	Check the configuration, sessions, users, images, *state.dir* and power
	commands, list what was found, and exit. Exits 1 on a problem. An unset
	*GREETD_SOCK* is fine.

*--preview* _FILE_
	Draw the screen to a PNG and exit. Needs no compositor or greetd.

*--size* _W_x_H_, *--scale* _S_
	The size and scale for *--preview*. Default _1920x1080_ at _1_.

*--preview-state* _STATE_
	What *--preview* shows: _idle_, _typing_, _revealed_, _visible_,
	_checking_, _failed_, _caps_, _info_, _error_, _offline_, _menu_,
	_users_, _power_ or _confirm_.

*--preview-battery* _PERCENT_[,charging] | none
	A sample battery for *--preview*. Default: the machine's own.

*--preview-wifi* _ARCS_ | none
	A sample Wi-Fi for *--preview*, _0_ (not connected) to _3_ lit arcs.
	Default: the machine's own.

*--preview-sessions* _NAME_[,_NAME_...]
	Sample sessions for *--preview*'s menu, in this order, instead of the
	ones installed. Default: the installed ones.

*--preview-avatar* _FILE_
	The picture for *--preview*'s user, a PNG or JPEG, instead of the
	user's own avatar.

*-h*, *--help*
	Print help and exit.

*-v*, *--version*
	Print the version and exit.

# EXIT STATUS

0 after a session starts, a *--preview* is written, *SIGTERM* or *SIGINT*,
or a clean *--check*. Non-zero when Wayland fails or *--check* finds a
problem. Losing greetd never exits: the error shows on screen.

# ENVIRONMENT

*SWEETER_LOG*
	_error_, _warn_, _info_ or _debug_. Default _info_.

*GREETD_SOCK*
	The greetd socket, set by greetd.

# FILES

_/etc/sweeter/config.toml_
	The configuration; see *sweeter*(5).

*state.dir*
	The remembered login and sessions, and the background cache.

# SEE ALSO

*sweeter*(5), *greetd*(1)
