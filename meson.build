project(
  'nautilus-iec-units',
  'c',
  version: '1.0.0',
  license: 'GPL-3.0-or-later',
  meson_version: '>=1.4',
  default_options: ['c_std=gnu11', 'warning_level=3', 'buildtype=debugoptimized'],
)

cc = meson.get_compiler('c')
glib = dependency('glib-2.0', version: '>=2.80')
gobject = dependency('gobject-2.0')
gmodule = dependency('gmodule-2.0')
nautilus = dependency('libnautilus-extension-4')
dl = dependency('dl')

add_project_arguments(
  '-D_GNU_SOURCE',
  '-DG_LOG_DOMAIN="nautilus-iec-units"',
  language: 'c',
)

core_sources = files('src/got-hook.c', 'src/iec-policy.c', 'src/iec-units.c')
core_inc = include_directories('src')

core = static_library(
  'iec-core',
  core_sources,
  dependencies: [glib, dl],
  pic: true,
)

install_mode = get_option('install_mode')
if install_mode == 'system'
  module_dir = nautilus.get_variable(pkgconfig: 'extensiondir')
else
  module_dir = get_option('prefix') / get_option('libdir') / meson.project_name()
endif

map_file = files('src/nautilus-iec-units.map')
module = shared_module(
  'nautilus-iec-units',
  'src/nautilus-iec-units.c',
  link_whole: core,
  include_directories: core_inc,
  dependencies: [glib, gobject, nautilus.partial_dependency(compile_args: true, includes: true)],
  link_args: [
    '-Wl,--version-script=' + map_file[0].full_path(),
    '-Wl,-z,nodelete',
    '-Wl,-z,now',
    '-Wl,-z,relro',
  ],
  link_depends: map_file,
  install: true,
  install_dir: module_dir,
)

loader = configure_file(
  input: 'loader/nautilus_iec_units.py.in',
  output: 'nautilus_iec_units.py',
  configuration: {'MODULE_PATH': module_dir / 'libnautilus-iec-units.so'},
)
if install_mode == 'user'
  install_data(loader, install_dir: get_option('datadir') / 'nautilus-python' / 'extensions')
endif

subdir('tests')
