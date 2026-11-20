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

*--preview-state* _STATE_
	What the screen shows in *--preview*: _idle_, _typing_, _revealed_,
	_visible_ (a visible prompt answered), _checking_, _failed_, _caps_
	(Caps Lock on), _info_ or _error_ (a text from greetd), _offline_
	(no greetd), _menu_ (the session menu open), _users_ (the switcher
	focused on Other user), _power_ (the power buttons focused, with a
	sample layout pill), _confirm_ (shut down waiting for its second
	press), or a sample battery beside a sample layout pill: _charging_,
	_low_ or _full_. Other states show the machine's own battery. Default
	_idle_.

*--check* [_options_]

# DESCRIPTION

*sweetgreet* is a login screen for *greetd*(1). greetd runs it inside a
Wayland compositor, for example _cage -s -- sweetgreet_. It logs to standard
error, which greetd connects to the virtual terminal under the compositor;
_cage -s -- systemd-cat -t sweetgreet sweetgreet_ sends it to the journal.

It shows the clock and the date over the background, and a frosted card with
the user's picture, full name and login name, the field, the session
selector and one status line. The machine's hostname is in the top left
corner, the keyboard layout in the top right when the keymap has more than
one, the user switcher in the bottom left and the power buttons in the
bottom right.
The login shown at start is the last one that logged in, else
*accounts.default*, else the first user in the switcher. With none of them,
or after choosing Other user, the field first asks for the login name.
Then the password and Enter, or a click on the arrow button, start the
login: greetd is asked only now, so typing, choosing another user or
pressing Escape before it never counts as a failed login. Any further
prompt greetd sends shows in the field and takes the next answer and Enter.
A hidden answer shows as dots; the eye shows it as typed. Escape during a
login cancels it, and goes back to the login name when it was typed. After greetd accepts the
session, *sweetgreet* exits and greetd starts the chosen session.

# SESSIONS

The sessions are the desktop entries in _wayland-sessions/_ under each
directory of *XDG_DATA_DIRS* (_/usr/local/share:/usr/share_ when unset),
sorted by name. A file name found in an earlier directory hides the same name
in later ones. Entries with *Hidden* or *NoDisplay* set to _true_, and those
whose *TryExec* program is not installed, are left out, and so are entries
without a *Name* and a valid *Exec*. At most 16 are shown.

The session starts with its *Exec* line, field codes removed, and with
*XDG_SESSION_TYPE=wayland*, *XDG_SESSION_DESKTOP* set to the file name
without _.desktop_, and *XDG_CURRENT_DESKTOP* set to its *DesktopNames*
joined by colons, else to the file name. *session.default* picks the
session shown first. When no file is found, *session.command* is the one
session, started with only *XDG_SESSION_TYPE*, and the status line says
so.

# USERS

The switcher in the bottom left corner offers the users of the passwd
database whose uid is within *UID_MIN* and *UID_MAX* of _/etc/login.defs_
(1000 to 60000 when it does not say) and whose shell is not _nologin_ or
_false_, without those in *accounts.hide*, sorted by login name. At most 8
are shown; the others can log in as Other user. Each shows its full name's
first letter, and the one on the card has the accent ring. Choosing a user
cancels a login in progress.

After greetd accepts a session, the login and the chosen session are
remembered in *state.dir*, if the login is one the switcher offers. Each
user comes back with their own last session, or *session.default* when it
is gone.

# POWER

The buttons in the bottom right corner suspend, reboot and shut down the
machine by running *power.suspend*, *power.reboot* and *power.shutdown*
without a shell. A button whose command is empty or not found is not shown.
Suspend runs at once; reboot and shut down run on a second press of the same
button within 4 seconds, and Escape cancels the first. Hovering or focusing
a button shows what it does. A command that fails or exits with a non-zero
status shows on the status line until the next key press.

# KEYBOARD

Tab and Shift+Tab move between the field, the session selector, the user
switcher and the power buttons. On the selector, Enter or an arrow key opens the menu, and
typing goes back to the field. On the switcher, the arrow keys move, Enter
chooses, and typing goes back to the field. On the power buttons the arrow
keys move and Enter presses. In the menu the arrow keys move, Enter picks a session, and Escape or
Tab closes it. Escape otherwise cancels a login in progress, as above, or
clears the field.

The status line shows a failed power command, else greetd's texts of the
last login, on up to two lines,
else that Caps Lock is on, else
that the configuration file was ignored, else why greetd cannot be reached,
else that no session file was found.
After a refused answer the field is outlined for a moment, and an empty Enter
does nothing until then. A refusal reads _Wrong password_, _Wrong code_ or
_Wrong password or code_, or why the account cannot log in (_Too many
attempts_, _Account expired_, _Password expired_, _Access denied_), else
_Login failed_. A text from PAM, such as a locked account's, shows before
it.

The picture is _/var/lib/AccountsService/icons/LOGIN_, else
*accounts.avatar_dir*/_LOGIN_, as a PNG or JPEG. Without one the card shows the full
name's first letter.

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

*--image* _PATH_
	Same as *--set background.image.path=*_PATH_.

*--dim* _PERCENT_
	Same as *--set background.image.dim=*_PERCENT_.

*--blur* _PIXELS_
	Same as *--set background.image.blur=*_PIXELS_.

*--user* _LOGIN_
	Same as *--set accounts.default=*_LOGIN_.

*--session* _NAME_
	Same as *--set session.default=*_NAME_.

*--output* _NAME_
	Same as *--set output.main=*_NAME_.

*--check*
	Report problems with the configuration, the flags, *GREETD_SOCK*,
	*accounts.avatar_dir*, *state.dir*, the background image, the
	sessions, the users, the remembered state and the power commands, and
	list the sessions and users found, then exit. Exits 1 if the
	configuration file or a flag was refused, if *GREETD_SOCK* is set but is
	not a socket, if *accounts.avatar_dir* or *state.dir* is set but is not
	a directory, if the _image_ background is missing, unreadable, too
	large or not a PNG or JPEG, if *session.default* names no session
	found, or if a power command is set but its program is not found. An unset *GREETD_SOCK* is fine: greetd sets it only for the
	greeter.

*-h*, *--help*
	Print help and exit.

*-v*, *--version*
	Print the version and exit.

# SIGNALS

*SIGTERM*, *SIGINT*
	Exit with status 0.

*SIGHUP*
	Logged and ignored.

*SIGCHLD*
	Collects a finished power command.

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

*state.dir*/_state_
	The last login and each login's last session.

_/etc/login.defs_
	*UID_MIN* and *UID_MAX* for the user switcher.

# SEE ALSO

*sweetgreet*(5), *greetd*(1)
