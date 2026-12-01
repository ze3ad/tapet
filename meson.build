project('tapet', 'c', version: '0.1.0', default_options: ['warning_level=2','c_std=c11'])
gtk = dependency('gtk4')
lshell = dependency('gtk4-layer-shell-0')
gst = dependency('gstreamer-1.0')
gst_video = dependency('gstreamer-video-1.0')
gdkpix = dependency('gdk-pixbuf-2.0')
cc = meson.get_compiler('c')
m = cc.find_library('m', required: false)
executable('tapet', 'src/main.c','src/picker.c','src/wallpaper.c','src/util.c',
  dependencies: [gtk, lshell, gst, gst_video, gdkpix, m],
  install: true)
install_data('assets/tapet.desktop', install_dir: join_paths(get_option('datadir'), 'applications'))
install_subdir('qml', install_dir: join_paths(get_option('datadir'), 'tapet'))
