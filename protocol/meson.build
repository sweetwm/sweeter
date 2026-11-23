wl_protocol_dir = wayland_protocols.get_variable('pkgdatadir')

protocols = [
	wl_protocol_dir / 'stable' / 'xdg-shell' / 'xdg-shell.xml',
	wl_protocol_dir / 'stable' / 'viewporter' / 'viewporter.xml',
	wl_protocol_dir / 'staging' / 'fractional-scale' / 'fractional-scale-v1.xml',
	wl_protocol_dir / 'staging' / 'cursor-shape' / 'cursor-shape-v1.xml',
	wl_protocol_dir / 'staging' / 'ext-idle-notify' / 'ext-idle-notify-v1.xml',
	wl_protocol_dir / 'unstable' / 'xdg-output' / 'xdg-output-unstable-v1.xml',
	# cursor-shape-v1 names zwp_tablet_tool_v2; every release ships this copy
	wl_protocol_dir / 'unstable' / 'tablet' / 'tablet-unstable-v2.xml',
]

protocol_src = []
protocol_headers = []

foreach xml : protocols
	base = fs.stem(xml)

	protocol_headers += custom_target(
		base + '-client-protocol.h',
		input: xml,
		output: base + '-client-protocol.h',
		command: [wayland_scanner, 'client-header', '@INPUT@', '@OUTPUT@'],
	)

	protocol_src += custom_target(
		base + '-protocol.c',
		input: xml,
		output: base + '-protocol.c',
		command: [wayland_scanner, 'private-code', '@INPUT@', '@OUTPUT@'],
	)
endforeach

sweeter_protocols = static_library(
	'sweeter-protocols',
	protocol_src,
	protocol_headers,
	dependencies: wayland_client,
)

sweeter_protocols_dep = declare_dependency(
	link_with: sweeter_protocols,
	# listing the headers as sources puts their build dir on the include path
	sources: protocol_headers,
)
