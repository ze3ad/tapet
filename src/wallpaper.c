#define _GNU_SOURCE
#include "wallpaper.h"
#include "util.h"
#include <gtk4-layer-shell/gtk4-layer-shell.h>
#include <gst/gst.h>
#include <gst/video/videooverlay.h>
#include <gdk/gdk.h>
#include <gio/gio.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

typedef enum { TR_FADE=0, TR_SLIDE_L, TR_SLIDE_R, TR_ZOOM, TR_N } TrType;
typedef struct {
  GtkWindow *win;
  GtkOverlay *overlay;
  GtkPicture *old_pic;
  GtkPicture *pic;
  GtkWidget *video_widget;
  GstElement *playbin;
  guint fade_tick;
  double fade;
} WallSurface;

static GPtrArray *surfaces; /* WallSurface* */
static char *current_path;

static void stop_video(WallSurface *s) {
  if (s->playbin) { gst_element_set_state(s->playbin, GST_STATE_NULL); gst_object_unref(s->playbin); s->playbin=NULL; }
  if (s->video_widget) { gtk_overlay_remove_overlay(s->overlay, s->video_widget); s->video_widget=NULL; }
}
static gboolean bus_cb(GstBus *bus, GstMessage *msg, gpointer data) {
  WallSurface *s=data; (void)bus;
  if (GST_MESSAGE_TYPE(msg)==GST_MESSAGE_EOS || GST_MESSAGE_TYPE(msg)==GST_MESSAGE_ERROR) {
    if (s->playbin) { gst_element_seek_simple(s->playbin,GST_FORMAT_TIME,GST_SEEK_FLAG_FLUSH|GST_SEEK_FLAG_KEY_UNIT,0); gst_element_set_state(s->playbin,GST_STATE_PLAYING); }
  }
  return TRUE;
}
static void set_picture_file(GtkPicture *pic, const char *path) {
  GdkPixbuf *pb = gdk_pixbuf_new_from_file_at_scale(path, 1920, 1080, TRUE, NULL);
  if (!pb) { gtk_picture_set_filename(pic, path); return; }
  GdkTexture *tex = gdk_texture_new_for_pixbuf(pb);
  gtk_picture_set_paintable(pic, GDK_PAINTABLE(tex));
  g_object_unref(tex); g_object_unref(pb);
}
static gboolean fade_tick_cb(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data) {
  WallSurface *s=user_data; (void)widget;(void)clock;
  s->fade += 0.06;
  if (s->fade >= 1.0) s->fade = 1.0;
  if (s->old_pic) gtk_widget_set_opacity(GTK_WIDGET(s->old_pic), 1.0 - s->fade);
  if (s->pic) gtk_widget_set_opacity(GTK_WIDGET(s->pic), s->fade);
  if (s->fade >= 1.0) {
    if (s->old_pic) { gtk_overlay_remove_overlay(s->overlay, GTK_WIDGET(s->old_pic)); s->old_pic=NULL; }
    s->fade_tick = 0; return FALSE;
  }
  return TRUE;
}
static void start_fade(WallSurface *s, GtkPicture *newpic, gboolean animate) {
  if (s->old_pic) { gtk_overlay_remove_overlay(s->overlay, GTK_WIDGET(s->old_pic)); s->old_pic=NULL; }
  s->old_pic = s->pic; s->pic = newpic;
  gtk_widget_set_opacity(GTK_WIDGET(s->pic), animate ? 0.0 : 1.0);
  gtk_overlay_add_overlay(s->overlay, GTK_WIDGET(s->pic));
  if (s->old_pic && animate) {
    s->fade = 0.0;
    if (!s->fade_tick) s->fade_tick = gtk_widget_add_tick_callback(GTK_WIDGET(s->win), fade_tick_cb, s, NULL);
  } else {
    if (s->old_pic) { gtk_overlay_remove_overlay(s->overlay, GTK_WIDGET(s->old_pic)); s->old_pic=NULL; }
    gtk_widget_set_opacity(GTK_WIDGET(s->pic), 1.0);
  }
}
static void clear_pics(WallSurface *s){ if(s->old_pic){gtk_overlay_remove_overlay(s->overlay,GTK_WIDGET(s->old_pic)); s->old_pic=NULL;} if(s->pic){gtk_overlay_remove_overlay(s->overlay,GTK_WIDGET(s->pic)); s->pic=NULL;} }
static void set_image_on(WallSurface *s, const char *path, gboolean animate) {
  stop_video(s);
  GtkPicture *p = GTK_PICTURE(gtk_picture_new());
  gtk_picture_set_can_shrink(p, TRUE); gtk_picture_set_content_fit(p, GTK_CONTENT_FIT_COVER);
  set_picture_file(p, path);
  gtk_widget_set_hexpand(GTK_WIDGET(p), TRUE); gtk_widget_set_vexpand(GTK_WIDGET(p), TRUE);
  start_fade(s, p, animate);
}
static void set_video_on(WallSurface *s, const char *path) {
  stop_video(s); clear_pics(s);
  s->playbin = gst_element_factory_make("playbin", NULL);
  GtkWidget *sinkw = gtk_picture_new();
  g_object_set(s->playbin, "uri", g_filename_to_uri(path, NULL, NULL), NULL);
  GstElement *sink = gst_element_factory_make("gtk4paintablesink", NULL);
  if (sink) {
    GdkPaintable *paintable=NULL; g_object_get(sink,"paintable",&paintable,NULL);
    gtk_picture_set_paintable(GTK_PICTURE(sinkw), paintable); if(paintable) g_object_unref(paintable);
    g_object_set(s->playbin, "video-sink", sink, NULL);
  }
  gtk_picture_set_content_fit(GTK_PICTURE(sinkw), GTK_CONTENT_FIT_COVER);
  gtk_widget_set_hexpand(sinkw, TRUE); gtk_widget_set_vexpand(sinkw, TRUE);
  s->video_widget = sinkw; gtk_overlay_add_overlay(s->overlay, s->video_widget);
  GstBus *bus = gst_element_get_bus(s->playbin); gst_bus_add_watch(bus, bus_cb, s); gst_object_unref(bus);
  gst_element_set_state(s->playbin, GST_STATE_PLAYING);
}

static void apply_to_surface(WallSurface *s, const char *path, gboolean animate) {
  if (tapet_is_image(path)) set_image_on(s, path, animate);
  else if (tapet_is_video(path)) set_video_on(s, path);
}
static void run_pywal(const char *path){
  const char *home=g_get_home_dir();
  char script[4096]; g_snprintf(script,sizeof(script),"%s/.config/tapet/apply_pywal.sh",home);
  if (!g_file_test(script,G_FILE_TEST_EXISTS)) return;
  char *argv[]={(char*)script,(char*)path,NULL};
  g_spawn_async(NULL,argv,NULL,G_SPAWN_SEARCH_PATH,NULL,NULL,NULL,NULL);
}
void tapet_wallpaper_set(const char *path, gboolean animate) {
  if (!path || !*path) return;
  g_free(current_path); current_path = g_strdup(path);
  tapet_save_current(path);
  for (guint i=0; i<surfaces->len; i++) apply_to_surface(g_ptr_array_index(surfaces,i), path, animate);
  run_pywal(path);
}



static gboolean on_ipc_in(GIOChannel *ch, GIOCondition cond, gpointer u) {
  (void)u;
  int fd = g_io_channel_unix_get_fd(ch);
  if (cond & G_IO_IN) {
    char buf[4096]; ssize_t n = read(fd, buf, sizeof(buf)-1);
    if (n > 0) {
      buf[n]=0; g_strstrip(buf);
      g_printerr("tapet ipc: %s\n", buf);
      if (g_str_has_prefix(buf, "set ")) tapet_wallpaper_set(buf+4, TRUE);
    }
  }
  g_io_channel_shutdown(ch, FALSE, NULL); g_io_channel_unref(ch);
  return FALSE;
}
static gboolean on_ipc_accept(GIOChannel *ch, GIOCondition cond, gpointer u) {
  (void)cond;(void)u;
  int fd = g_io_channel_unix_get_fd(ch);
  int cfd = accept(fd, NULL, NULL);
  if (cfd < 0) return TRUE;
  GIOChannel *cch = g_io_channel_unix_new(cfd);
  g_io_channel_set_encoding(cch, NULL, NULL);
  g_io_channel_set_close_on_unref(cch, TRUE);
  g_io_add_watch(cch, G_IO_IN|G_IO_HUP|G_IO_ERR, on_ipc_in, NULL);
  return TRUE;
}
void tapet_ipc_start(void) {
  const char *sp = tapet_socket_path();
  unlink(sp);
  int fd = socket(AF_UNIX, SOCK_STREAM, 0);
  if (fd < 0) return;
  struct sockaddr_un a; memset(&a,0,sizeof(a)); a.sun_family=AF_UNIX;
  g_strlcpy(a.sun_path, sp, sizeof(a.sun_path));
  if (bind(fd, (struct sockaddr*)&a, sizeof(a))<0 || listen(fd, 8)<0) { close(fd); return; }
  GIOChannel *ch = g_io_channel_unix_new(fd);
  g_io_channel_set_close_on_unref(ch, TRUE);
  g_io_add_watch(ch, G_IO_IN, on_ipc_accept, NULL);
}
int tapet_ipc_send_set(const char *path) {
  int fd = socket(AF_UNIX, SOCK_STREAM, 0);
  if (fd < 0) return -1;
  struct sockaddr_un a; memset(&a,0,sizeof(a)); a.sun_family=AF_UNIX;
  g_strlcpy(a.sun_path, tapet_socket_path(), sizeof(a.sun_path));
  if (connect(fd,(struct sockaddr*)&a,sizeof(a))<0) { close(fd); return -1; }
  char buf[4096]; g_snprintf(buf,sizeof(buf),"set %s", path);
  write(fd, buf, strlen(buf));
  close(fd); return 0;
}
static WallSurface *create_surface_for_monitor(GtkApplication *app, GdkMonitor *mon) {
  WallSurface *s = g_new0(WallSurface,1);
  s->win = GTK_WINDOW(gtk_application_window_new(app));
  gtk_layer_init_for_window(s->win);
  gtk_layer_set_layer(s->win, GTK_LAYER_SHELL_LAYER_BACKGROUND);
  if (mon) gtk_layer_set_monitor(s->win, mon);
  gtk_layer_set_anchor(s->win, GTK_LAYER_SHELL_EDGE_TOP, TRUE);
  gtk_layer_set_anchor(s->win, GTK_LAYER_SHELL_EDGE_BOTTOM, TRUE);
  gtk_layer_set_anchor(s->win, GTK_LAYER_SHELL_EDGE_LEFT, TRUE);
  gtk_layer_set_anchor(s->win, GTK_LAYER_SHELL_EDGE_RIGHT, TRUE);
  gtk_layer_set_exclusive_zone(s->win, -1);
  gtk_layer_set_keyboard_mode(s->win, GTK_LAYER_SHELL_KEYBOARD_MODE_NONE);
  s->overlay = GTK_OVERLAY(gtk_overlay_new());
  gtk_window_set_child(s->win, GTK_WIDGET(s->overlay));
  GtkWidget *base = gtk_box_new(GTK_ORIENTATION_VERTICAL,0);
  gtk_overlay_set_child(s->overlay, base);
  s->pic = GTK_PICTURE(gtk_picture_new());
  gtk_picture_set_content_fit(s->pic, GTK_CONTENT_FIT_COVER);
  gtk_widget_set_hexpand(GTK_WIDGET(s->pic), TRUE); gtk_widget_set_vexpand(GTK_WIDGET(s->pic), TRUE);
  gtk_overlay_add_overlay(s->overlay, GTK_WIDGET(s->pic));
  gtk_window_present(s->win);
  return s;
}

static void sync_monitors(GtkApplication *app) {
  GdkDisplay *d = gdk_display_get_default();
  GListModel *mons = gdk_display_get_monitors(d);
  guint n = g_list_model_get_n_items(mons);
  if (n == 0) n = 1;
  while (surfaces->len < n) {
    GdkMonitor *m = (surfaces->len < g_list_model_get_n_items(mons)) ? g_list_model_get_item(mons, surfaces->len) : NULL;
    WallSurface *s = create_surface_for_monitor(app, m);
    if (m) g_object_unref(m);
    g_ptr_array_add(surfaces, s);
    if (current_path) apply_to_surface(s, current_path, FALSE);
  }
}

static void on_monitors_changed(GListModel *m, guint pos, guint rem, guint add, gpointer app) {
  (void)m;(void)pos;(void)rem;(void)add; sync_monitors(GTK_APPLICATION(app));
}

void tapet_wallpaper_init(GtkApplication *app) {
  surfaces = g_ptr_array_new();
  sync_monitors(app);
  GListModel *mons = gdk_display_get_monitors(gdk_display_get_default());
  g_signal_connect(mons, "items-changed", G_CALLBACK(on_monitors_changed), app);
}
