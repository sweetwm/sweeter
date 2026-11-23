project(
	'sweeter',
	'c',
	version: '0.1.0',
	license: 'GPL-3.0-or-later',
	meson_version: '>= 1.1.0',
	default_options: [
		'c_std=c17',
		'warning_level=2',
	],
)

cc = meson.get_compiler('c')

add_project_arguments(
	'-DSWEETER_VERSION="' + meson.project_version() + '"',
	'-D_GNU_SOURCE',
	cc.get_supported_arguments(
		'-Wshadow',
		'-Wconversion',
		'-Wno-sign-conversion',
		'-Wmissing-prototypes',
		'-Wstrict-prototypes',
	),
	language: 'c',
)

# full RELRO wherever it is built, not only under a distribution's flags
add_project_link_arguments(
	cc.get_supported_link_arguments('-Wl,-z,relro', '-Wl,-z,now'),
	language: 'c',
)

fs = import('fs')

cairo = dependency('cairo')
# system includes, so GLib's headers stay out of our warning flags
pangocairo = dependency('pangocairo', include_type: 'system')
libm = cc.find_library('m', required: false)
# the render worker
threads = dependency('threads')
wayland_client = dependency('wayland-client')
xkbcommon = dependency('xkbcommon')
libjpeg = dependency('libjpeg')
# IJG libjpeg installs the same libjpeg.pc but lacks libjpeg-turbo's extended
# colour spaces
cc.has_header_symbol(
	'jpeglib.h',
	'JCS_EXT_BGRX',
	prefix: '#include <stdio.h>',
	dependencies: libjpeg,
	required: true,
)
# cursor-shape-v1 arrived in 1.32
wayland_protocols = dependency('wayland-protocols', version: '>= 1.32')
wayland_scanner = find_program(
	dependency('wayland-scanner', native: true).get_variable('wayland_scanner'),
	native: true,
)

subdir('protocol')

# vendored TOML parser: our sanitizers and fuzzer instrument it, but it is not
# written to our warning flags
tomlc17_dep = declare_dependency(
	link_with: static_library(
		'tomlc17',
		'third_party/tomlc17/tomlc17.c',
		c_args: '-w',
	),
	include_directories: include_directories(
		'third_party/tomlc17',
		is_system: true,
	),
)

sweeter_inc = include_directories('src')

sweeter = executable(
	'sweeter',
	'src/main.c',
	'src/accounts/avatar.c',
	'src/accounts/user.c',
	'src/accounts/users.c',
	'src/app/check.c',
	'src/app/hardware.c',
	'src/app/preview.c',
	'src/app/run.c',
	'src/app/signals.c',
	'src/app/worker.c',
	'src/background/blur.c',
	'src/background/draw.c',
	'src/background/frost.c',
	'src/background/job.c',
	'src/background/wallpaper.c',
	'src/cache/cache.c',
	'src/config/args.c',
	'src/config/load.c',
	'src/config/parse.c',
	'src/config/schema.c',
	'src/fs/file.c',
	'src/greetd/conversation.c',
	'src/greetd/refusal.c',
	'src/greetd/reply.c',
	'src/greetd/request.c',
	'src/greetd/socket.c',
	'src/image/image.c',
	'src/image/jpeg.c',
	'src/input/compose.c',
	'src/input/focus.c',
	'src/input/input.c',
	'src/input/key.c',
	'src/input/keyboard.c',
	'src/input/secret.c',
	'src/input/symbols.c',
	'src/log.c',
	'src/net/wifi.c',
	'src/netlink.c',
	'src/power/battery.c',
	'src/power/lid.c',
	'src/power/power.c',
	'src/power/uevent.c',
	'src/render/icon.c',
	'src/render/text.c',
	'src/sessions/entry.c',
	'src/sessions/exec.c',
	'src/sessions/sessions.c',
	'src/state/state.c',
	'src/ui/area.c',
	'src/ui/card.c',
	'src/ui/clock.c',
	'src/ui/draw.c',
	'src/ui/field.c',
	'src/ui/pills.c',
	'src/ui/place.c',
	'src/ui/power.c',
	'src/ui/session.c',
	'src/ui/status.c',
	'src/ui/theme.c',
	'src/ui/ui.c',
	'src/ui/users.c',
	'src/utf8.c',
	'src/wayland/backdrop.c',
	'src/wayland/buffer.c',
	'src/wayland/display.c',
	'src/wayland/idle.c',
	'src/wayland/outputs.c',
	'src/wayland/panel.c',
	'src/wayland/parts.c',
	'src/wayland/pointer.c',
	'src/wayland/scale.c',
	'src/wayland/seat.c',
	'src/wayland/window.c',
	include_directories: sweeter_inc,
	dependencies: [
		cairo,
		libjpeg,
		libm,
		pangocairo,
		threads,
		tomlc17_dep,
		wayland_client,
		xkbcommon,
		sweeter_protocols_dep,
	],
	install: true,
)

subdir('doc')

# a package's files; other systems pick their own config and greeter user
if get_option('system_files')
	install_data(
		'config/sweeter.toml',
		install_dir: get_option('sysconfdir') / 'sweeter',
		rename: 'config.toml',
	)
	install_data(
		'config/tmpfiles.conf',
		install_dir: get_option('prefix') / 'lib' / 'tmpfiles.d',
		rename: 'sweeter.conf',
	)
endif

# test/ is private and never pushed
if fs.exists('test/meson.build')
	subdir('test')
endif
