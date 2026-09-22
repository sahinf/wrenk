project('wrenk', 'c',
	version: '0.1',
	license: 'MIT',
	default_options: [
		'c_std=c11',
		'warning_level=2',
		'werror=false',
	],
)

cc = meson.get_compiler('c')

wayland_client = dependency('wayland-client')
wayland_scanner_dep = dependency('wayland-scanner', native: true)
math = cc.find_library('m', required: false)
wayland_scanner = find_program(wayland_scanner_dep.get_variable(pkgconfig: 'wayland_scanner'))

protocol_dir = meson.current_source_dir() / 'protocol'

protocols = {
	'wlr-output-power-management-unstable-v1': 'wlr-output-power-management-unstable-v1.xml',
	'color-management-v1': 'color-management-v1.xml',
}

wl_protos_src = []
wl_protos_headers = []

foreach name, xml : protocols
	xml_path = protocol_dir / xml
	wl_protos_src += custom_target(
		name + '-client-protocol-c',
		input: xml_path,
		output: '@BASENAME@-client-protocol.c',
		command: [wayland_scanner, 'private-code', '@INPUT@', '@OUTPUT@'],
	)
	wl_protos_headers += custom_target(
		name + '-client-protocol-h',
		input: xml_path,
		output: '@BASENAME@-client-protocol.h',
		command: [wayland_scanner, 'client-header', '@INPUT@', '@OUTPUT@'],
	)
endforeach

add_project_arguments(
	'-Wundef',
	'-Wmissing-prototypes',
	'-Wstrict-prototypes',
	'-Wold-style-definition',
	'-Wno-unused-parameter',
	language: 'c',
)

common_deps = [wayland_client, math]
shim_deps = common_deps + [cc.find_library('dl', required: false)]

wl_proto_lib = static_library('wrenk-protos',
	wl_protos_src + wl_protos_headers,
	dependencies: wayland_client,
)

wl_proto_dep = declare_dependency(
	link_with: wl_proto_lib,
	include_directories: include_directories('.'),
)

executable('wrenk',
	files(
		'src/main.c',
		'src/registry.c',
		'src/output.c',
		'src/power.c',
		'src/color.c',
		'src/run.c',
	),
	dependencies: common_deps + [wl_proto_dep],
	install: true,
)

shared_library('wrenkshim',
	files('src/shim.c'),
	dependencies: shim_deps + [wl_proto_dep],
	install: true,
)

subdir('completions')

