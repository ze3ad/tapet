#ifndef TAPET_WALLPAPER_H
#define TAPET_WALLPAPER_H
#include <gtk/gtk.h>
void tapet_wallpaper_init(GtkApplication *app);
void tapet_wallpaper_set(const char *path, gboolean animate);
void tapet_wallpaper_show_picker(void);
void tapet_ipc_start(void);
int tapet_ipc_send_set(const char *path);
#endif
