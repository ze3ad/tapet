#define _GNU_SOURCE
#include "picker.h"
#include "wallpaper.h"
#include "util.h"
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

static GPid picker_pid = 0;
static char pidfile[256];

static const char *get_pidfile(void) {
  if (!pidfile[0]) g_snprintf(pidfile,sizeof(pidfile),"/run/user/%d/tapet-picker.pid", getuid());
  return pidfile;
}
static pid_t read_picker_pid(void) {
  gchar *c=NULL; gsize l=0;
  if (!g_file_get_contents(get_pidfile(), &c, &l, NULL)) return 0;
  pid_t p = (pid_t)atoi(c); g_free(c);
  if (p>0 && kill(p,0)==0) return p;
  unlink(get_pidfile()); return 0;
}
static void write_picker_pid(pid_t p) {
  char b[32]; g_snprintf(b,sizeof(b),"%d",p);
  g_file_set_contents(get_pidfile(), b, strlen(b), NULL);
}

static void on_picker_exit(GPid pid, gint status, gpointer user_data) {
  (void)status; (void)user_data;
  g_spawn_close_pid(pid);
  if (picker_pid == pid) picker_pid = 0;
  unlink(get_pidfile());
}

GtkWindow *tapet_picker_new(GtkApplication *app) { (void)app; return NULL; }

static const char *find_qml(void) {
  static char buf[4096];
  const char *paths[] = {
    "/usr/local/share/tapet/qml/Main.qml",
    "/usr/share/tapet/qml/Main.qml",
    "/home/keru/tapet/qml/Main.qml",
    NULL
  };
  for (int i=0; paths[i]; i++) if (g_file_test(paths[i], G_FILE_TEST_EXISTS)) return paths[i];
  ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf)-1);
  if (n>0) { buf[n]=0; char *d=g_path_get_dirname(buf);
    char *p=g_build_filename(d,"../share/tapet/qml/Main.qml",NULL);
    if(g_file_test(p,G_FILE_TEST_EXISTS)){ g_strlcpy(buf,p,sizeof(buf)); g_free(p); g_free(d); return buf; }
    g_free(p); g_free(d);
  }
  return NULL;
}

void tapet_picker_present(void) {
  pid_t existing = read_picker_pid();
  if (existing > 0) { kill(existing, SIGTERM); unlink(get_pidfile()); picker_pid=0; return; }
  const char *qml = find_qml();
  if (!qml) { g_warning("tapet: picker QML not found"); return; }
  const char *qs = g_find_program_in_path("quickshell");
  char *argv_qs[] = {(char*)(qs?qs:"quickshell"), "-p", (char*)qml, NULL};
  char *argv_qs2[] = {"qs", "-p", (char*)qml, NULL};
  GError *err=NULL;
  char **argv = qs ? argv_qs : argv_qs2;
  if (!g_spawn_async(NULL, argv, NULL, G_SPAWN_DO_NOT_REAP_CHILD|G_SPAWN_SEARCH_PATH, NULL, NULL, &picker_pid, &err)) {
    g_warning("tapet: failed to launch quickshell: %s", err->message);
    g_error_free(err); picker_pid=0; return;
  }
  write_picker_pid(picker_pid);
  g_child_watch_add(picker_pid, on_picker_exit, NULL);
}
