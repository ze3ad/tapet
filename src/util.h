#ifndef TAPET_UTIL_H
#define TAPET_UTIL_H
#include <glib.h>
#include <gtk/gtk.h>
void tapet_ensure_dirs(void);
const char *tapet_wallpaper_dir(void);
const char *tapet_config_path(void);
char *tapet_load_current(void);
void tapet_save_current(const char *path);
const char *tapet_socket_path(void);
gboolean tapet_is_video(const char *path);
gboolean tapet_is_image(const char *path);
#endif
