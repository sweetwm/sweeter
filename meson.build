project(
	'sweetgreet',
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
	'-DSWEETGREET_VERSION="' + meson.project_version() + '"',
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

fs = import('fs')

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

sweetgreet_inc = include_directories('src')

sweetgreet = executable(
	'sweetgreet',
	'src/main.c',
	'src/config/args.c',
	'src/config/load.c',
	'src/config/parse.c',
	'src/config/schema.c',
	'src/fs/file.c',
	'src/log.c',
	include_directories: sweetgreet_inc,
	dependencies: tomlc17_dep,
	install: true,
)

subdir('doc')

# test/ is private and never pushed
if fs.exists('test/meson.build')
	subdir('test')
endif
