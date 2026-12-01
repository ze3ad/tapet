#define _GNU_SOURCE
#include "util.h"
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char wpdir[4096];
static char cfgpath[4096];
static char cfgdir[4096];
static char sockpath[4096];

void tapet_ensure_dirs(void) {
  const char *home = g_get_home_dir();
  g_snprintf(wpdir, sizeof(wpdir), "%s/wallpapers", home);
  g_snprintf(cfgdir, sizeof(cfgdir), "%s/.config/tapet", home);
  g_snprintf(cfgpath, sizeof(cfgpath), "%s/config", cfgdir);
  g_mkdir_with_parents(wpdir, 0755);
  g_mkdir_with_parents(cfgdir, 0755);
}
const char *tapet_wallpaper_dir(void) { if (!wpdir[0]) tapet_ensure_dirs(); return wpdir; }
const char *tapet_config_path(void) { if (!cfgpath[0]) tapet_ensure_dirs(); return cfgpath; }
const char *tapet_socket_path(void) { if(!sockpath[0]) g_snprintf(sockpath,sizeof(sockpath),"/run/user/%d/tapet.sock", getuid()); return sockpath; }
char *tapet_load_current(void) {
  gchar *data=NULL; gsize len=0;
  if (g_file_get_contents(tapet_config_path(), &data, &len, NULL)) {
    g_strstrip(data);
    if (*data) return data;
    g_free(data);
  }
  return NULL;
}
void tapet_save_current(const char *path) {
  g_file_set_contents(tapet_config_path(), path ? path : "", path ? strlen(path) : 0, NULL);
}
static gboolean has_ext(const char *path, const char *const *exts) {
  const char *e = strrchr(path, '.'); if(!e) return FALSE; e++;
  for (int i=0; exts[i]; i++) if (g_ascii_strcasecmp(e, exts[i])==0) return TRUE;
  return FALSE;
}
gboolean tapet_is_video(const char *path) {
  static const char *exts[]={"mp4","mkv","webm","mov","avi","m4v","gif","gifv",NULL};
  return has_ext(path, exts);
}
gboolean tapet_is_image(const char *path) {
  static const char *exts[]={"png","jpg","jpeg","webp","bmp","tiff","avif","jxl",NULL};
  return has_ext(path, exts);
}
