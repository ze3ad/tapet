#define _GNU_SOURCE
#include "picker.h"
#include "wallpaper.h"
#include "util.h"
#include <gdk-pixbuf/gdk-pixbuf.h>

static GtkWindow *picker_win;

typedef struct { char *path; GtkPicture *pic; } ThumbCtx;

static GdkTexture *texture_from_file(const char *path) {
  GdkPixbuf *pb = gdk_pixbuf_new_from_file_at_scale(path, 320, 180, TRUE, NULL);
  if (!pb) return NULL;
  GdkTexture *t = gdk_texture_new_for_pixbuf(pb);
  g_object_unref(pb);
  return t;
}

static void on_activate(GtkGridView *view, guint pos, gpointer user_data) {
  (void)view; GListModel *model = G_LIST_MODEL(user_data);
  GtkStringObject *obj = g_list_model_get_item(model, pos);
  if (!obj) return;
  const char *path = gtk_string_object_get_string(obj);
  tapet_wallpaper_set(path, TRUE);
  g_object_unref(obj);
}

static void setup_item(GtkSignalListItemFactory *f, GtkListItem *item, gpointer u) {
  (void)f; (void)u;
  GtkBox *box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 4));
  GtkPicture *pic = GTK_PICTURE(gtk_picture_new());
  gtk_picture_set_content_fit(pic, GTK_CONTENT_FIT_COVER);
  gtk_widget_set_size_request(GTK_WIDGET(pic), 240, 135);
  gtk_widget_add_css_class(GTK_WIDGET(pic), "thumb");
  GtkLabel *lbl = GTK_LABEL(gtk_label_new(""));
  gtk_label_set_ellipsize(lbl, PANGO_ELLIPSIZE_END);
  gtk_box_append(box, GTK_WIDGET(pic));
  gtk_box_append(box, GTK_WIDGET(lbl));
  gtk_list_item_set_child(item, GTK_WIDGET(box));
}

static void bind_item(GtkSignalListItemFactory *f, GtkListItem *item, gpointer u) {
  (void)f; (void)u;
  GtkBox *box = GTK_BOX(gtk_list_item_get_child(item));
  GtkPicture *pic = GTK_PICTURE(gtk_widget_get_first_child(GTK_WIDGET(box)));
  GtkLabel *lbl = GTK_LABEL(gtk_widget_get_next_sibling(GTK_WIDGET(pic)));
  GtkStringObject *obj = GTK_STRING_OBJECT(gtk_list_item_get_item(item));
  const char *path = gtk_string_object_get_string(obj);
  char *bn = g_path_get_basename(path);
  gtk_label_set_text(lbl, bn); g_free(bn);
  if (tapet_is_image(path)) {
    GdkTexture *t = texture_from_file(path);
    if (t) { gtk_picture_set_paintable(pic, GDK_PAINTABLE(t)); g_object_unref(t); }
    else gtk_picture_set_filename(pic, path);
  } else {
    gtk_picture_set_paintable(pic, NULL);
  }
}

static void on_open_dir(GtkButton *b, gpointer u) {
  (void)b; (void)u;
  char *cmd=g_strdup_printf("xdg-open '%s'", tapet_wallpaper_dir());
  g_spawn_command_line_async(cmd,NULL); g_free(cmd);
}
static gboolean on_close_req(GtkWindow*w,gpointer u){(void)u; gtk_widget_set_visible(GTK_WIDGET(w), FALSE); return TRUE;}

static GtkStringList *load_wallpapers(void) {
  GtkStringList *sl = gtk_string_list_new(NULL);
  GDir *d = g_dir_open(tapet_wallpaper_dir(), 0, NULL);
  if (!d) return sl;
  const char *name;
  GPtrArray *arr = g_ptr_array_new_with_free_func(g_free);
  while ((name = g_dir_read_name(d))) {
    char *p = g_build_filename(tapet_wallpaper_dir(), name, NULL);
    if (tapet_is_image(p) || tapet_is_video(p)) g_ptr_array_add(arr, p);
    else g_free(p);
  }
  g_dir_close(d);
  g_ptr_array_sort(arr, (GCompareFunc)g_strcmp0);
  for (guint i=0;i<arr->len;i++) gtk_string_list_append(sl, g_ptr_array_index(arr,i));
  g_ptr_array_unref(arr);
  return sl;
}

static void refresh_grid(GtkGridView *grid) {
  GtkStringList *sl = load_wallpapers();
  GtkNoSelection *sel = GTK_NO_SELECTION(gtk_no_selection_new(G_LIST_MODEL(sl)));
  gtk_grid_view_set_model(grid, GTK_SELECTION_MODEL(sel));
  g_signal_connect(grid, "activate", G_CALLBACK(on_activate), sl);
}

GtkWindow *tapet_picker_new(GtkApplication *app) {
  if (picker_win) return picker_win;
  picker_win = GTK_WINDOW(gtk_application_window_new(app));
  gtk_window_set_title(picker_win, "Tapet");
  gtk_window_set_default_size(picker_win, 980, 640);

  GtkBox *root = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 10));
  gtk_widget_set_margin_top(GTK_WIDGET(root), 12); gtk_widget_set_margin_bottom(GTK_WIDGET(root),12);
  gtk_widget_set_margin_start(GTK_WIDGET(root),12); gtk_widget_set_margin_end(GTK_WIDGET(root),12);

  GtkBox *bar = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
  GtkLabel *title = GTK_LABEL(gtk_label_new("Wallpapers"));
  gtk_widget_add_css_class(GTK_WIDGET(title), "title");
  GtkButton *open_dir = GTK_BUTTON(gtk_button_new_with_label("Open folder"));
  GtkButton *refresh = GTK_BUTTON(gtk_button_new_with_label("Refresh"));
  gtk_box_append(bar, GTK_WIDGET(title));
  gtk_box_append(bar, gtk_label_new(g_strdup_printf("(%s)", tapet_wallpaper_dir())));
  GtkWidget *sp = gtk_box_new(GTK_ORIENTATION_HORIZONTAL,0); gtk_widget_set_hexpand(sp,TRUE);
  gtk_box_append(bar, sp);
  gtk_box_append(bar, GTK_WIDGET(open_dir));
  gtk_box_append(bar, GTK_WIDGET(refresh));

  GtkSignalListItemFactory *factory = GTK_SIGNAL_LIST_ITEM_FACTORY(gtk_signal_list_item_factory_new());
  g_signal_connect(factory, "setup", G_CALLBACK(setup_item), NULL);
  g_signal_connect(factory, "bind", G_CALLBACK(bind_item), NULL);
  GtkGridView *grid = GTK_GRID_VIEW(gtk_grid_view_new(NULL, GTK_LIST_ITEM_FACTORY(factory)));
  gtk_grid_view_set_max_columns(grid, 4);
  gtk_grid_view_set_min_columns(grid, 2);

  GtkScrolledWindow *sw = GTK_SCROLLED_WINDOW(gtk_scrolled_window_new());
  gtk_widget_set_vexpand(GTK_WIDGET(sw), TRUE);
  gtk_scrolled_window_set_child(sw, GTK_WIDGET(grid));
  gtk_box_append(root, GTK_WIDGET(bar));
  gtk_box_append(root, GTK_WIDGET(sw));
  gtk_window_set_child(picker_win, GTK_WIDGET(root));

  refresh_grid(grid);
  g_signal_connect_swapped(refresh, "clicked", G_CALLBACK(refresh_grid), grid);
  g_signal_connect(open_dir, "clicked", G_CALLBACK(on_open_dir), NULL);

  GtkCssProvider *css = gtk_css_provider_new();
  gtk_css_provider_load_from_string(css, "window{background:#111; color:#ddd;} .thumb{border-radius:8px;} .title{font-size:18px; font-weight:700;} button{background:#222; color:#ddd; border:1px solid #333; padding:6px 10px; border-radius:6px;}");
  gtk_style_context_add_provider_for_display(gdk_display_get_default(), GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

  g_signal_connect(picker_win, "close-request", G_CALLBACK(on_close_req), NULL);
  return picker_win;
}

void tapet_picker_present(void) {
  if (picker_win) gtk_window_present(picker_win);
}
