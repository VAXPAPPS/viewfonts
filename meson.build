project('viewfonts', ['cpp'],
  version: '0.1.0',
  meson_version: '>= 0.62.0',
  default_options: [
    'warning_level=2',
    'werror=false',
    'cpp_std=c++20',
  ],
)

cpp = meson.get_compiler('cpp')

enki_dep       = dependency('enki', required: true)
threads_dep    = dependency('threads', required: true)
fontconfig_dep = dependency('fontconfig', required: true)
dbus_dep       = dependency('dbus-1', required: false)
m_dep          = cpp.find_library('m', required: false)

vfonts_deps = [
  enki_dep,
  threads_dep,
  fontconfig_dep,
]
vfonts_args = ['-Wno-missing-field-initializers']

if dbus_dep.found()
  vfonts_deps += dbus_dep
  vfonts_args += ['-DVFONTS_HAS_DBUS=1']
endif

if m_dep.found()
  vfonts_deps += m_dep
endif

vfonts_src = files(
  'src/main.cpp',
  'src/core/font_engine.cpp',
  'src/core/global_menu_exporter.cpp',
  'src/core/native_file_dialog.cpp',
  'src/ui/viewfonts_app.cpp',
)

vfonts_inc = [
  include_directories('src', 'src/core', 'src/ui'),
]

executable('viewfonts',
  vfonts_src,
  include_directories: vfonts_inc,
  dependencies: vfonts_deps,
  cpp_args: vfonts_args,
  install: true,
)

install_data('viewfonts.desktop',
  install_dir: get_option('datadir') / 'applications'
)

install_data('logo/vviewfonts.svg',
  install_dir: get_option('datadir') / 'icons/hicolor/scalable/apps',
  rename: 'viewfonts.svg',
)

install_data('logo/vviewfonts.svg',
  install_dir: get_option('datadir') / 'icons/hicolor/scalable/apps',
  rename: 'org.vaxp.viewfonts.svg',
)

install_data('logo/vviewfonts.svg',
  install_dir: get_option('datadir') / 'pixmaps',
  rename: 'viewfonts.svg',
)

install_subdir('locales',
  install_dir: get_option('datadir') / 'viewfonts',
)

