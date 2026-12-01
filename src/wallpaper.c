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
  GtkWidget *old_w;
  GtkWidget *cur_w;
  GtkWidget *video_widget;
  GstElement *playbin;
  char *current;
  guint tick;
  gint64 start_us;
  double dur;
  TrType type;
} TapetWall;

static TapetWall W;

static void stop_video(void) {
  if (W.playbin) {
    gst_element_set_state(W.playbin, GST_STATE_NULL);
    gst_object_unref(W.playbin);
    W.playbin = NULL;
  }
  if (W.video_widget) {
    gtk_overlay_remove_overlay(W.overlay, W.video_widget);
    W.video_widget = NULL;
  }
}

static gboolean bus_cb(GstBus *bus, GstMessage *msg, gpointer data) {
  (void)bus; (void)data;
  if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_EOS || GST_MESSAGE_TYPE(msg) == GST_MESSAGE_ERROR) {
    if (W.playbin) {
      gst_element_seek_simple(W.playbin, GST_FORMAT_TIME, GST_SEEK_FLAG_FLUSH|GST_SEEK_FLAG_KEY_UNIT, 0);
      gst_element_set_state(W.playbin, GST_STATE_PLAYING);
    }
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
  (void)widget; (void)clock; (void)user_data;
  W.fade += 0.06;
  if (W.fade >= 1.0) W.fade = 1.0;
  if (W.old_pic) gtk_widget_set_opacity(GTK_WIDGET(W.old_pic), 1.0 - W.fade);
  gtk_widget_set_opacity(GTK_WIDGET(W.pic), W.fade);
  if (W.fade >= 1.0) {
    if (W.old_pic) { gtk_overlay_remove_overlay(W.overlay, GTK_WIDGET(W.old_pic)); W.old_pic = NULL; }
    W.fade_tick = 0;
    return FALSE;
  }
  return TRUE;
}

static void start_fade(GtkPicture *newpic, gboolean animate) {
  if (W.old_pic) { gtk_overlay_remove_overlay(W.overlay, GTK_WIDGET(W.old_pic)); W.old_pic = NULL; }
  W.old_pic = W.pic;
  W.pic = newpic;
  gtk_widget_set_opacity(GTK_WIDGET(W.pic), animate ? 0.0 : 1.0);
  gtk_overlay_add_overlay(W.overlay, GTK_WIDGET(W.pic));
  if (W.old_pic && animate) {
    W.fade = 0.0;
    if (!W.fade_tick) W.fade_tick = gtk_widget_add_tick_callback(GTK_WIDGET(W.win), fade_tick_cb, NULL, NULL);
  } else {
    if (W.old_pic) { gtk_overlay_remove_overlay(W.overlay, GTK_WIDGET(W.old_pic)); W.old_pic = NULL; }
    gtk_widget_set_opacity(GTK_WIDGET(W.pic), 1.0);
  }
}

static void set_image(const char *path, gboolean animate) {
  stop_video();
  GtkPicture *p = GTK_PICTURE(gtk_picture_new());
  gtk_picture_set_can_shrink(p, TRUE);
  gtk_picture_set_content_fit(p, GTK_CONTENT_FIT_COVER);
  set_picture_file(p, path);
  gtk_widget_set_hexpand(GTK_WIDGET(p), TRUE);
  gtk_widget_set_vexpand(GTK_WIDGET(p), TRUE);
  start_fade(p, animate);
}

static void clear_pics(void){
  if (W.old_pic) { gtk_overlay_remove_overlay(W.overlay, GTK_WIDGET(W.old_pic)); W.old_pic=NULL; }
  if (W.pic) { gtk_overlay_remove_overlay(W.overlay, GTK_WIDGET(W.pic)); W.pic=NULL; }
}
static void set_video(const char *path) {
  stop_video();
  clear_pics();
  gtk_widget_set_hexpand(W.video_widget, TRUE);
  gtk_widget_set_vexpand(W.video_widget, TRUE);

  W.playbin = gst_element_factory_make("playbin", NULL);
  GtkWidget *sinkw = gtk_picture_new();
  g_object_set(W.playbin, "uri", g_filename_to_uri(path, NULL, NULL), NULL);
  GstElement *sink = gst_element_factory_make("gtk4paintablesink", NULL);
  if (sink) {
    GdkPaintable *paintable = NULL;
    g_object_get(sink, "paintable", &paintable, NULL);
    gtk_picture_set_paintable(GTK_PICTURE(sinkw), paintable);
    if (paintable) g_object_unref(paintable);
    g_object_set(W.playbin, "video-sink", sink, NULL);
  }
  gtk_picture_set_content_fit(GTK_PICTURE(sinkw), GTK_CONTENT_FIT_COVER);
  gtk_widget_set_hexpand(sinkw, TRUE);
  gtk_widget_set_vexpand(sinkw, TRUE);
  W.video_widget = sinkw;
  gtk_overlay_add_overlay(W.overlay, W.video_widget);
  GstBus *bus = gst_element_get_bus(W.playbin);
  gst_bus_add_watch(bus, bus_cb, NULL);
  gst_object_unref(bus);
  gst_element_set_state(W.playbin, GST_STATE_PLAYING);
}

void tapet_wallpaper_set(const char *path, gboolean animate) {
  if (!path || !*path) return;
  g_free(W.current); W.current = g_strdup(path);
  tapet_save_current(path);
  if (tapet_is_image(path)) set_image(path, animate);
  else if (tapet_is_video(path)) set_video(path);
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
void tapet_wallpaper_init(GtkApplication *app) {
  W.win = GTK_WINDOW(gtk_application_window_new(app));
  gtk_layer_init_for_window(W.win);
  gtk_layer_set_layer(W.win, GTK_LAYER_SHELL_LAYER_BACKGROUND);
  gtk_layer_set_anchor(W.win, GTK_LAYER_SHELL_EDGE_TOP, TRUE);
  gtk_layer_set_anchor(W.win, GTK_LAYER_SHELL_EDGE_BOTTOM, TRUE);
  gtk_layer_set_anchor(W.win, GTK_LAYER_SHELL_EDGE_LEFT, TRUE);
  gtk_layer_set_anchor(W.win, GTK_LAYER_SHELL_EDGE_RIGHT, TRUE);
  gtk_layer_set_exclusive_zone(W.win, -1);
  gtk_layer_set_keyboard_mode(W.win, GTK_LAYER_SHELL_KEYBOARD_MODE_NONE);
  W.overlay = GTK_OVERLAY(gtk_overlay_new());
  gtk_window_set_child(W.win, GTK_WIDGET(W.overlay));
  GtkWidget *base = gtk_box_new(GTK_ORIENTATION_VERTICAL,0);
  gtk_overlay_set_child(W.overlay, base);
  W.pic = GTK_PICTURE(gtk_picture_new());
  gtk_picture_set_content_fit(W.pic, GTK_CONTENT_FIT_COVER);
  gtk_widget_set_hexpand(GTK_WIDGET(W.pic), TRUE);
  gtk_widget_set_vexpand(GTK_WIDGET(W.pic), TRUE);
  gtk_overlay_add_overlay(W.overlay, GTK_WIDGET(W.pic));
  gtk_window_present(W.win);
}
