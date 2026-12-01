# Tapet

Lightweight Wayland wallpaper daemon with a GTK4 picker. Supports images, GIFs, and videos via GStreamer.

## Features
- Layer-shell background wallpaper (wlroots/Wayland)
- Image support: png/jpg/webp/bmp/tiff/avif/jxl
- Animated/video support: gif/mp4/mkv/webm/mov/avi/m4v
- Simple GTK4 grid picker
- Fade transition on image change
- Config at `~/.config/tapet/config`, wallpapers in `~/wallpapers`

## Build
```bash
meson setup build
ninja -C build
sudo ninja -C build install
```

## Usage
```bash
tapet            # start daemon and set saved wallpaper
tapet pick       # open picker
tapet set /path/to/wallpaper.mp4
```
