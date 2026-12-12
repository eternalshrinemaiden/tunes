project('tunes', 'c',
  version: '0.3.0',
  default_options: ['warning_level=2', 'c_std=c11']
)

# Android: pixiewood не предоставляет GStreamer, поэтому собираем монорепозиторий
# GStreamer как subproject — его модули (gstreamer, gst-plugins-base, …) сами
# регистрируют глобальные overrides для gstreamer-1.0/gstreamer-pbutils-1.0,
# поэтому последующие dependency() находят его без системного pkg-config.
if host_machine.system() == 'android'
  # glib собираем на верхнем уровне явно и раньше GStreamer:
  #  1) чтобы к нему применились опции из pixiewood android.cross ([glib:...]);
  #  2) чтобы glib взял свои wrap'ы libffi/pcre2, а не meson-ports-вариант
  #     libffi из дерева GStreamer (у него нет опций tests/doc, которые задаёт
  #     pixiewood, — иначе конфигурация падает с "Unknown option libffi:tests").
  subproject('glib')
  # Верхнеуровневый gtk нужен раньше GStreamer: иначе gstreamer-full объявляет
  # собственный subproject «gtk» (для gst-плагина gtk), и libadwaita потом не
  # может использовать верхнеуровневый gtk («Subproject subprojects/gtk
  # required but not found»). Порядок гарантирует, что gtk/pango/cairo/
  # harfbuzz/fontconfig/gdk-pixbuf резолвятся из wrap'ов pixiewood.
  subproject('gtk')

  subproject('gstreamer-full', required: true, default_options: [
    'introspection=disabled',
    'doc=disabled',
    'gtk_doc=disabled',
    'tests=disabled',
    'examples=disabled',
    'benchmarks=disabled',
    'nls=disabled',
    'tools=disabled',
    'python=disabled',
    'gtk=disabled',
    'devtools=disabled',
    'ges=disabled',
    'rtsp_server=disabled',
    'sharp=disabled',
    'rs=disabled',
    'gst-examples=disabled',
    'libnice=disabled',
    'tls=disabled',
    'webrtc=disabled',
    'qt5=disabled',
    'qt6=disabled',
    'orc=disabled',
    'base=enabled',
    'good=enabled',
    'bad=enabled',
    'ugly=disabled',
    'libav=disabled',
  ])
endif

deps = [
  dependency('libadwaita-1'),
  dependency('gstreamer-1.0'),
  dependency('gstreamer-pbutils-1.0'),
  dependency('gdk-pixbuf-2.0'),
]

# Локализация: строки в исходниках — русские, английский и немецкий лежат в
# po/. Исходные строки остаются msgid'ами, а переводы подбираются из установленных
# каталогов locale. GETTEXT_PACKAGE нужен glib/gi18n.h, LOCALEDIR — bindtextdomain.
i18n = import('i18n')

# Константы сборки отдаём коду через сгенерированный config.h. Единый источник
# версии — project(version:): отсюда её берёт диалог «О программе» (APP_VERSION),
# а ту же версию получает шаблон метаинформации ниже — номер не дублируется.
conf = configuration_data()
conf.set_quoted('APP_ID', 'org.svyata.tunes')
conf.set_quoted('APP_VERSION', meson.project_version())
conf.set_quoted('GETTEXT_PACKAGE', 'tunes')
conf.set_quoted('LOCALEDIR', get_option('prefix') / get_option('localedir'))
conf.set_quoted('RESOURCE_PREFIX', '/org/svyata/tunes')
config_h = configure_file(output: 'config.h', configuration: conf)

inc = include_directories('src', 'src/ui')

gnome = import('gnome')

resources = gnome.compile_resources(
  'tunes-resources',
  'src/tunes.gresource.xml',
  source_dir: 'src',
  c_name: 'tunes',
)

sources = files(
  'src/main.c',
  'src/track.c',
  'src/cache.c',
  'src/scanner.c',
  'src/watcher.c',
  'src/playlist.c',
  'src/favorites.c',
  'src/player.c',
  'src/state.c',
  'src/settings.c',
  'src/android_permissions.c',
  'src/stats.c',
  'src/tag_editor.c',
  'src/ui/ui_helpers.c',
  'src/ui/track_menu.c',
  'src/ui/track_info_dialog.c',
  'src/ui/track_list.c',
  'src/ui/view_controls.c',
  'src/ui/media_browser.c',
  'src/ui/album_detail_page.c',
  'src/ui/artist_detail_page.c',
  'src/ui/albums_view.c',
  'src/ui/artists_view.c',
  'src/ui/genres_view.c',
  'src/ui/tracks_view.c',
  'src/ui/search_view.c',
  'src/ui/playlists_view.c',
  'src/ui/library_view.c',
  'src/ui/queue_view.c',
  'src/ui/player_bar.c',
  'src/ui/settings_dialog.c',
  'src/ui/window.c',
)

# Для Android-сборки через pixiewood исполняемый файл должен быть помечен как
# android_exe_type: 'application' (требуется meson >= 1.9). На десктопе kwarg не
# передаём: так обычная сборка не зависит от свежего meson и не ломается.
exe_kwargs = {}
if host_machine.system() == 'android' and meson.version().version_compare('>=1.9')
  exe_kwargs += {'android_exe_type': 'application'}
endif

executable('tunes', sources, resources, config_h,
  include_directories: inc,
  dependencies: deps,
  install: true,
  kwargs: exe_kwargs,
)

# Файлы интеграции с рабочим столом нужны для Flatpak и системной установки.
install_data('data/org.svyata.tunes.desktop',
  install_dir: get_option('datadir') / 'applications',
)
# Метаинформация генерируется из шаблона: версия текущего релиза берётся из
# project(version:), чтобы не править номер в нескольких файлах.
metainfo = configure_file(
  input: 'data/org.svyata.tunes.metainfo.xml.in',
  output: 'org.svyata.tunes.metainfo.xml',
  configuration: {'VERSION': meson.project_version()},
)
install_data(metainfo,
  install_dir: get_option('datadir') / 'metainfo',
)
install_data('data/icons/org.svyata.tunes.svg',
  install_dir: get_option('datadir') / 'icons' / 'hicolor' / 'scalable' / 'apps',
)

subdir('po')
