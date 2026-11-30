sweeter(5)

# NAME

sweeter - configuration file for the sweeter greeter

# DESCRIPTION

*sweeter*(1) reads _/etc/sweeter/config.toml_, or the file given with
*--config*. Every key is optional. One bad key ignores the whole file: the
greeter starts with the defaults and *sweeter --check* says why. Any key but
the arrays can also be set with *--set* _KEY_=_VALUE_.

Colours are _"#rrggbb"_ or _"#rrggbbaa"_. Paths are absolute.

# BACKGROUND

*background.mode*
	_solid_, _gradient_, _radial_, _layered_ or _image_. Default
	_"layered"_.

*background.color*
	The _solid_ colour, and what shows before the background is ready.
	Default _"#23262e"_.

*background.gradient.top_left*, *.top_right*, *.bottom_left*, *.bottom_right*
	The _gradient_ corners. Defaults _"#262a35"_, _"#2a2d3a"_, _"#2a2d3a"_,
	_"#24262f"_.

*background.radial.center*, *background.radial.edge*
	The _radial_ colours. Defaults _"#262935"_ and _"#1f222b"_.

*background.radial.center_x*, *background.radial.center_y*
	Its centre in percent, 0 to 100. Default _50_.

*background.radial.radius*
	Its radius in percent, 1 to 200. Default _100_.

*background.layered.base*
	_solid_, _gradient_ or _radial_. Default _"radial"_.

*[[background.layered.blob]]*
	Up to four soft patches, each with *color*, *x*, *y* and *size* in
	percent. Replaces the default three. Only in the file.

*background.image.path*
	A PNG or JPEG for the _image_ mode. Default _""_.

*background.image.fit*
	_fill_, _fit_, _center_ or _stretch_. Default _"fill"_.

*background.image.dim*
	Percent of black over the image, 0 to 100. Default _35_.

*background.image.blur*
	Blur in pixels, 0 to 100. Default _24_.

# CLOCK

*clock.enabled*, *date.enabled*
	Show the time and the date. Default _true_.

*clock.format*, *date.format*
	*strftime*(3) formats. Defaults _"%H:%M"_ and _"%A, %B %-d"_.

# ACCOUNTS

*accounts.list*
	Show the user switcher. False starts with the login name typed first
	and shows no user. Default _true_.

*accounts.default*
	The login shown when none is remembered. Default _""_, the first user.

*accounts.hide*
	Logins left out of the user switcher, at most 16. Only in the file.
	Default _[]_.

*accounts.avatar_dir*
	Pictures named after each login, PNG or JPEG. Default _""_.

# INPUT

*input.reveal_toggle*
	Show the eye that reveals the password. Default _true_.

# OUTPUT

*output.main*
	The output that shows the card when the window spans several, such as
	_HDMI-A-1_. Default _""_, the largest.

*output.zoom*
	The UI's size in percent, up to _300_; _100_ or less never enlarges
	it. Default _0_, as on a 1920x1080 screen.

# STATUS

*status.battery*
	Show the battery level, on a machine with one. Default _true_.

*status.wifi*
	Show the Wi-Fi link and its strength, on a machine with a wireless
	interface. Default _true_.

# SESSION

*session.default*
	The session chosen at start, such as _sway_. Default _""_, the first.

*session.command*
	The session to start when no session file is found, as a desktop entry
	*Exec* line. Default _""_.

*session.console*
	List Console, the login's shell on the text console, last among the
	sessions; it is listed anyway when there is no other. Default _true_.

# POWER

*power.suspend*, *power.reboot*, *power.shutdown*
	The power button commands, run without a shell. Empty hides the
	button. Defaults _"systemctl suspend"_, _"systemctl reboot"_,
	_"systemctl poweroff"_.

*power.idle_suspend_battery*, *power.idle_suspend_ac*
	Minutes without input before *power.suspend* runs, on battery and on
	mains power; 0 for never. Defaults _20_ and _0_.

# STATE

*state.dir*
	Where the last login and the background cache are kept. Empty
	disables both. Default _"/var/cache/sweeter"_.

# THEME

*theme.font*, *theme.clock_font*
	Pango font descriptions. Defaults _"Inter, sans-serif"_ and
	_"Inter, sans-serif Light"_.

*theme.text*, *theme.muted*, *theme.dim*
	Text colours. Defaults _"#e6e8ee"_, _"#9aa1b0"_, _"#6c7385"_.

*theme.panel*, *theme.border*, *theme.field*
	The card's tint, edges and field. Defaults _"#282c369e"_,
	_"#ffffff14"_, _"#1f2229"_.

*theme.menu*
	The session menu's and the power tooltip's fill. Default _"#282c36ff"_.

*theme.accent*, *theme.accent2*
	The accent gradient. Defaults _"#7aa2f7"_ and _"#9d8cf5"_.

*theme.ok*, *theme.warning*, *theme.error*
	Status colours. Defaults _"#9ece6a"_, _"#e0af68"_, _"#f7768e"_.

# EXAMPLE

```
[background]
color = "#1a1b26"

[session]
default = "sway"
```

# SEE ALSO

*sweeter*(1)
