sweetgreet(5)

# NAME

sweetgreet - configuration file for the sweetgreet greeter

# DESCRIPTION

*sweetgreet*(1) reads _/etc/sweetgreet/config.toml_, or the file given with
*--config*. The file is TOML and optional; every key has a default. There is
no per-user configuration: the greeter runs before anyone logs in, as the
greeter user, which must be able to read the file.

The file is applied only when every key in it is valid. An unknown key, a
wrong type or a bad value ignores the whole file: the greeter still starts
with the defaults and the flags. *sweetgreet --check* reports the problem
without starting.

Every key can also be set with *--set* _KEY_=_VALUE_, which wins over the
file, except the blobs, which are an array of tables.

Booleans are _true_ or _false_. Integers are TOML integers within the range
given. Colours are _"#rrggbb"_ or _"#rrggbbaa"_.
Strings are at most 127 bytes of
UTF-8 without control characters. Paths are empty or absolute, at most 255
bytes; _~_ means nothing, since the greeter user has no home.

# BACKGROUND

The background is drawn once per screen size, off the main thread, and kept
in the cache (see *state.dir*). The card is frosted glass over it, with a
soft shadow. Until the background is ready, and when it cannot be drawn,
the screen shows *background.color*.

*background.mode*
	_solid_, _gradient_, _radial_, _layered_ or _image_. Default
	_"layered"_, a scene of soft colour patches.

*background.color*
	The first frame's colour, the _solid_ mode's colour, and what shows
	around and through an image. Default _"#23262e"_.

*background.gradient.top_left*, *.top_right*, *.bottom_left*, *.bottom_right*
	The four corners of the _gradient_ mode, blended across the screen.
	Defaults _"#262a35"_, _"#2a2d3a"_, _"#2a2d3a"_ and _"#24262f"_.

*background.radial.center*, *background.radial.edge*
	The _radial_ mode's colours. Defaults _"#262935"_ and _"#1f222b"_.

*background.radial.center_x*, *background.radial.center_y*
	Its centre in percent of the screen's width and height, 0 to 100.
	Default _50_.

*background.radial.radius*
	Its radius in percent of the distance to the farthest corner, 1 to 200.
	Default _100_.

*background.layered.base*
	The _layered_ mode's base: _solid_, _gradient_ or _radial_. Default
	_"radial"_.

*[[background.layered.blob]]*
	Up to four soft patches over the base, each a table with *color*, *x*
	and *y* (its centre in percent of the screen, 0 to 100) and *size* (its
	reach in percent, 1 to 100). It fades from its colour, alpha included,
	to nothing. Listing blobs replaces the default three; a key left out
	takes _"#3b4a6b"_, _50_, _50_ and _30_. Only in the file.

*background.image.path*
	The _image_ mode's picture, a PNG or JPEG the greeter user can read, as
	an absolute path. Default _""_.

*background.image.fit*
	_fill_ covers the screen, _fit_ shows all of it, _center_ keeps its
	size, _stretch_ ignores its shape. Default _"fill"_.

*background.image.dim*
	Percent of black over the picture, 0 to 100. Default _35_.

*background.image.blur*
	Blur in logical pixels, 0 to 100; 0 for none. Default _24_.

# CLOCK

*clock.enabled*
	Show the time. Default _true_.

*clock.format*
	The time as a *strftime*(3) format, in the language of *LC_TIME*.
	Default _"%H:%M"_.

*date.enabled*
	Show the date under the time. Default _true_.

*date.format*
	The date as a *strftime*(3) format. Default _"%A, %B %-d"_.

The clock moves on each minute, or each second when a format shows seconds.
A format that gives nothing, or text with control characters, shows an empty
line.

# ACCOUNTS

*accounts.default*
	The login shown at start when no login is remembered, or the
	remembered one is no longer in the user switcher. Empty means the first
	user in the switcher, or, with none, the login name is typed first.
	Default _""_.

*accounts.hide*
	Login names left out of the user switcher, as an array of at most 16
	strings. They can still log in as Other user. Only in the file, not
	with *--set*. Default _[]_.

*accounts.avatar_dir*
	A directory of pictures named after each login, tried after
	_/var/lib/AccountsService/icons/LOGIN_. Each is a PNG, cut to its centre
	square, a PNG or JPEG. The greeter user must be able to read it.
	Without a picture the
	card shows the full name's first letter. Default _""_.

# INPUT

*input.reveal_toggle*
	Show the eye in the field that shows a hidden answer as typed. It
	starts hidden for each answer. Shown text passes through the font
	renderer, which keeps copies the greeter cannot wipe. Default _true_.

# OUTPUT

*output.main*
	When the greeter's window covers several outputs, as *cage*(1) gives
	it, the output that shows the clock, the card and the corners, by
	connector name such as _HDMI-A-1_. Each output gets its own fitted
	background. While a laptop's lid is closed, its own panel (_eDP-\*_ or
	_LVDS-\*_) is passed over for any other output.
	Empty, or a name not found, picks the largest output, then the
	leftmost. A compositor that puts the window on one output decides
	itself. Default _""_.

# STATUS

*status.battery*
	Show the battery's level in the top right corner, on a machine with
	one, read from the kernel. The level bar turns the warning colour at
	20 % and the error colour at 10 % while on battery power; a bolt shows
	while plugged in. A device's own battery, such as a wireless mouse's,
	never counts. Default _true_.

# SESSION

*session.default*
	The session chosen at start: a session file's name without _.desktop_,
	such as _sway_, else its *Name*. Empty, or a name not found, chooses the
	first by name. See *sweetgreet*(1) for where sessions come from.
	Default _""_.

*session.command*
	The session to start when no session file is found, as a desktop entry
	*Exec* line: arguments split at spaces, double quotes around an argument
	with spaces, and inside them a backslash before _"_, _`_, _$_ and _\\_.
	Field codes such as _%U_ are dropped and _%%_ is a percent sign. At most
	1023 bytes and 64 arguments. greetd runs it through the user's shell,
	and *sweetgreet* quotes every argument so the shell gets them back
	exactly. It starts with *XDG_SESSION_TYPE=wayland*. Empty, with no
	session file, means a login has no session to start. Default _""_.

# POWER

*power.suspend*, *power.reboot*, *power.shutdown*
	The commands behind the power buttons, as desktop entry *Exec* lines
	split as for *session.command*, run directly without a shell and with
	the greeter's environment. The program is looked up on *PATH*. An empty
	value, or a program not found, hides the button. At most 1023 bytes.
	Defaults _"systemctl suspend"_, _"systemctl reboot"_ and _"systemctl
	poweroff"_, which ask systemd-logind; with elogind, set _"loginctl
	suspend"_ and so on. The greeter user needs logind's permission, which
	polkit gives an active session by default.

# STATE

*state.dir*
	A directory of the greeter user's own, made if missing. The background
	cache goes in _cache/_ inside it, with at most four entries, and the
	last login and each login's last session in _state_, mode 0600. An
	empty value, or a directory the greeter cannot use, means no cache and
	nothing remembered: the background is drawn each start. Default
	_"/var/cache/sweetgreet"_.

# THEME

*theme.font*
	The font as a Pango font description: a comma-separated list of
	families, then optional style words such as _Light_ or _Bold_. Sizes
	come from the layout. Default _"Inter, sans-serif"_.

*theme.clock_font*
	The font of the time, the same way. Default
	_"Inter, sans-serif Light"_.

*theme.text*
	The colour of the time, the names and what is typed. Default
	_"#e6e8ee"_.

*theme.muted*
	The colour of the date, the field's icons and greetd's info texts.
	Default _"#9aa1b0"_.

*theme.dim*
	The colour of the login name and the field's placeholder. Default
	_"#6c7385"_.

*theme.panel*
	The tint over the card's frosted glass, and the session menu's fill.
	Default _"#282c369e"_.

*theme.border*
	The edges of the card, the session selector and its menu. Default
	_"#ffffff14"_.

*theme.field*
	The field's fill, and the arrow on its button. Default _"#1f2229"_.

*theme.accent*, *theme.accent2*
	The two ends of the gradient on the picture's ring and the button; the
	accent also draws the field's ring and caret. Defaults _"#7aa2f7"_ and
	_"#9d8cf5"_.

*theme.ok*
	The battery's level and its bolt. Default _"#9ece6a"_.

*theme.warning*
	Caps Lock, an ignored configuration file and a battery at 20 % or
	less. Default _"#e0af68"_.

*theme.error*
	A refused answer, greetd's errors and a battery at 10 % or less.
	Default _"#f7768e"_.

# EXAMPLE

```
[background]
color = "#1a1b26"

[session]
default = "sway"
```

# SEE ALSO

*sweetgreet*(1)
