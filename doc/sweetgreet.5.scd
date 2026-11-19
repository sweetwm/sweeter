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
file.

Booleans are _true_ or _false_. Colours are _"#rrggbb"_ or _"#rrggbbaa"_.
Strings are at most 127 bytes of
UTF-8 without control characters. Paths are empty or absolute, at most 255
bytes; _~_ means nothing, since the greeter user has no home.

# BACKGROUND

*background.color*
	The background colour. Default _"#23262e"_.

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
	The login name asked for at start, so only its prompts remain. Empty
	means the login name is typed first. Default _""_.

*accounts.avatar_dir*
	A directory of pictures named after each login, tried after
	_/var/lib/AccountsService/icons/LOGIN_. Each is a PNG, cut to its centre
	square. The greeter user must be able to read it. Without a picture the
	card shows the full name's first letter. Default _""_.

# INPUT

*input.reveal_toggle*
	Show the eye in the field that shows a hidden answer as typed. It
	starts hidden for each answer. Shown text passes through the font
	renderer, which keeps copies the greeter cannot wipe. Default _true_.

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
	The card's fill, usually see-through. Default _"#282c369e"_.

*theme.border*
	The edges of the card, the session selector and its menu. Default
	_"#ffffff14"_.

*theme.field*
	The field's fill, and the arrow on its button. Default _"#1f2229"_.

*theme.accent*, *theme.accent2*
	The two ends of the gradient on the picture's ring and the button; the
	accent also draws the field's ring and caret. Defaults _"#7aa2f7"_ and
	_"#9d8cf5"_.

*theme.warning*
	Caps Lock and an ignored configuration file. Default _"#e0af68"_.

*theme.error*
	A refused answer and greetd's errors. Default _"#f7768e"_.

# EXAMPLE

```
[background]
color = "#1a1b26"

[session]
default = "sway"
```

# SEE ALSO

*sweetgreet*(1)
