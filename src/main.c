#define _GNU_SOURCE
#include <gtk/gtk.h>
#include <gst/gst.h>
#include "util.h"
#include "wallpaper.h"
#include "picker.h"

static void on_activate(GtkApplication *app, gpointer user_data) {
  (void)user_data;
  tapet_ensure_dirs();
  tapet_wallpaper_init(app);
  tapet_ipc_start();
  char *cur = tapet_load_current();
  if (cur) { tapet_wallpaper_set(cur, FALSE); g_free(cur); }
}

static void on_pick(GSimpleAction *a, GVariant *p, gpointer app) {
  (void)a; (void)p;
  GtkWindow *w = tapet_picker_new(GTK_APPLICATION(app));
  gtk_window_present(w);
}
static void on_startup(GtkApplication*app,gpointer u){
  (void)u;
  if (g_strcmp0(g_getenv("TAPET_PICK"),"1")==0)
    g_action_group_activate_action(G_ACTION_GROUP(app),"pick",NULL);
}

static int cmd_set(const char *path) {
  tapet_ensure_dirs();
  if (!path) { g_printerr("tapet set <path>\n"); return 1; }
  tapet_save_current(path);
  if (tapet_ipc_send_set(path) == 0) g_print("set %s\n", path);
  else g_print("saved %s\n", path);
  return 0;
}

int main(int argc, char **argv) {
  gst_init(&argc, &argv);
  tapet_ensure_dirs();
  if (argc >= 3 && g_strcmp0(argv[1], "set") == 0) return cmd_set(argv[2]);
  if (argc >= 2 && g_strcmp0(argv[1], "pick") == 0) { tapet_picker_present(); 
    /* keep process alive briefly so quickshell launches */ g_usleep(500000); return 0; }
  GtkApplication *app = gtk_application_new("dev.tapet.Wallpaper", G_APPLICATION_NON_UNIQUE);
  GSimpleAction *pick = g_simple_action_new("pick", NULL);
  g_signal_connect(pick, "activate", G_CALLBACK(on_pick), app);
  g_action_map_add_action(G_ACTION_MAP(app), G_ACTION(pick));
  g_signal_connect(app, "activate", G_CALLBACK(on_activate), NULL);
  g_signal_connect(app, "startup", G_CALLBACK(on_startup), NULL);
  int st = g_application_run(G_APPLICATION(app), 1, argv);
  g_object_unref(app);
  return st;
}
