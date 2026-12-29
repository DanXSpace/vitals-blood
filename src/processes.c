#define _GNU_SOURCE
#include "processes.h"
#include <SDL3/SDL.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <json-c/json.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/pidfd.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

typedef uint64_t U;
#define NA UINT64_MAX
typedef struct {
  pid_t pid;
  U start, ticks, bytes;
  bool app;
} Counter;
typedef struct {
  Counter sample;
  pid_t parent, root;
  uid_t uid;
  U cpu, rss, pss, io;
  unsigned members, first, windows;
  bool group, cpu_partial;
  char state, name[64], user[32];
} Row;
typedef struct {
  pid_t owner;
  U address;
  int workspace;
  char name[96], title[256];
} Window;
typedef struct {
  Row *rows;
  unsigned count, raw_count;
  Window *windows;
  unsigned window_count;
} Snapshot;

static Snapshot *pending, *published, *view;
static bool pending_ready;
static Counter *before;
static unsigned before_count, before_cap;
static unsigned *group_scratch;
static unsigned group_cap;
static char *worker_reply;
static size_t worker_reply_cap;
static U last_time, last_awake;
static const char *message = "";
static int events = -1;

// /proc handles pin a process instance, never a future owner of the numeric
// PID. Only the sampler uses this bounded cache. Actions always take fresh
// handles.
typedef struct {
  pid_t pid;
  int stat, io;
  bool seen, kthread;
} Handles;
static Handles handles[2048];
static unsigned slots;
typedef struct {
  uid_t uid;
  char name[32];
} User;
static User user_cache[64];
static unsigned user_filled;
static ino_t passwd_ino;
static struct timespec passwd_mtime;
static bool passwd_valid;
static U pagesize_cache, clk_tck_cache;
static void retire(Handles *h) {
  if (!h->pid)
    return;
  if (h->stat >= 0)
    close(h->stat);
  if (h->io >= 0)
    close(h->io);
  *h = (Handles){0};
}
static void sweep(void) {
  for (unsigned i = 0; i < slots; i++) {
    if (!handles[i].seen)
      retire(&handles[i]);
    handles[i].seen = false;
  }
}

static void release(Snapshot *s) {
  if (s) {
    free(s->rows);
    free(s->windows);
    free(s);
  }
}
void proc_publish(void) {
  if (!pending_ready)
    return;
  pending_ready = false;
  if (published != view)
    release(published);
  published = pending;
  pending = NULL;
}
void proc_acquire(void) {
  if (view != published)
    release(view);
  view = published;
}
static void clear_handles(void) {
  for (unsigned i = 0; i < slots; i++)
    retire(&handles[i]);
  slots = 0;
}
void proc_shutdown(void) {
  clear_handles();
  pending_ready = false;
  release(pending);
  if (view != published)
    release(view);
  release(published);
  pending = published = view = NULL;
  free(before);
  before = NULL;
  before_count = before_cap = 0;
  free(group_scratch);
  group_scratch = NULL;
  group_cap = 0;
  free(worker_reply);
  worker_reply = NULL;
  worker_reply_cap = 0;
  last_time = last_awake = 0;
  user_filled = 0;
  passwd_valid = false;
  if (events >= 0)
    close(events);
  events = -1;
}
static U ns(void) {
  struct timespec t;
  clock_gettime(CLOCK_BOOTTIME, &t);
  return (U)t.tv_sec * 1000000000 + t.tv_nsec;
}
static void copy(char *dst, size_t cap, const char *src) {
  if (!src)
    src = "";
  size_t n = strnlen(src, cap - 1);
  while (n && ((unsigned char)src[n] & 0xc0) == 0x80)
    n--;
  for (size_t i = 0; i < n; i++)
    dst[i] = iscntrl((unsigned char)src[i]) ? ' ' : src[i];
  dst[n] = 0;
}
static ssize_t read_one(int dir, const char *file, char *out, size_t cap) {
  int fd = openat(dir, file, O_RDONLY | O_CLOEXEC);
  if (fd < 0)
    return -1;
  ssize_t n = read(fd, out, cap - 1);
  close(fd);
  if (n >= 0)
    out[n] = 0;
  return n;
}
static int directory(pid_t pid) {
  char path[48];
  snprintf(path, sizeof path, "/proc/%d", pid);
  return open(path, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
}
static bool read_stat(int fd, Row *p, int dir, const char *path, bool kthread,
                      bool *is_kthread) {
  struct stat st;
  char buf[2048];
  if (kthread) {
    st.st_uid = 0;
  } else if (path ? fstatat(dir, path, &st, 0) : fstat(fd, &st))
    return false;
  ssize_t n = pread(fd, buf, sizeof buf - 1, 0);
  if (n <= 0)
    return false;
  buf[n] = 0;
  char *name = strchr(buf, '('), *end = strrchr(buf, ')');
  if (!name || !end || name >= end || end[1] != ' ' || !end[2] || end[3] != ' ')
    return false;
  *end = 0;
  p->uid = st.st_uid;
  p->sample.pid = atoi(buf);
  p->state = end[2];
  copy(p->name, sizeof p->name, name + 1);
  if (!pagesize_cache)
    pagesize_cache = (U)sysconf(_SC_PAGESIZE);
  U flags = 0;
  char *cursor = end + 4;
  for (int key = 4; key <= 24; key++) {
    if (*cursor == '-')
      cursor++;
    if (*cursor < '0' || *cursor > '9')
      return false;
    U v = 0;
    while (*cursor >= '0' && *cursor <= '9')
      v = v * 10 + (*cursor++ - '0');
    if (*cursor++ != ' ')
      return false;
    switch (key) {
    case 4:
      p->parent = v;
      break;
    case 9:
      flags = v;
      break;
    case 14:
      p->sample.ticks = v;
      break;
    case 15:
      p->sample.ticks += v;
      break;
    case 22:
      p->sample.start = v;
      break;
    case 24:
      p->rss = v * pagesize_cache / 1024;
      break;
    }
  }
  bool kt = p->uid == 0 && (flags & 0x00200000ULL) != 0;
  if (kthread && !kt)
    return false;
  if (is_kthread)
    *is_kthread = kt;
  return p->sample.pid > 0;
}
static bool identity(int dir, Row *p) {
  int fd = openat(dir, "stat", O_RDONLY | O_CLOEXEC);
  if (fd < 0)
    return false;
  bool ok = read_stat(fd, p, -1, NULL, false, NULL);
  close(fd);
  return ok;
}
static U io_bytes(Handles *h, int dir, const char *path) {
  char buf[512];
  if (h->io < 0)
    h->io = openat(dir, path, O_RDONLY | O_CLOEXEC);
  if (h->io < 0)
    return NA;
  ssize_t n = pread(h->io, buf, sizeof buf - 1, 0);
  if (n <= 0) {
    close(h->io);
    h->io = -1;
    return NA;
  }
  buf[n] = 0;
  char *r = strstr(buf, "\nread_bytes: "), *w = strstr(buf, "\nwrite_bytes: ");
  if (!r || !w)
    return NA;
  return strtoull(r + 13, NULL, 10) + strtoull(w + 14, NULL, 10);
}
static U pss(int fd) {
  char buf[1024];
  if (read_one(fd, "smaps_rollup", buf, sizeof buf) <= 0)
    return NA;
  char *s = strstr(buf, "\nPss:");
  return s ? strtoull(s + 5, NULL, 10) : NA;
}
static bool protected(const Row *p) {
  static const char *session[] = {"Hyprland",
                                  "systemd",
                                  "systemd-logind",
                                  "dbus-daemon",
                                  "dbus-broker",
                                  "dbus-broker-lau",
                                  "hyprlock",
                                  "hypridle",
                                  "swaylock",
                                  "wayland",
                                  "gnome-shell",
                                  "kwin_wayland",
                                  "sway",
                                  "uwsm",
                                  "login",
                                  "greetd",
                                  "ssh-agent",
                                  "Xwayland",
                                  "polkitd",
                                  "seatd",
                                  "xdg-desktop-por",
                                  "xdg-document-po",
                                  "pipewire",
                                  "wireplumber",
                                  "omarchy-shell",
                                  "quickshell",
                                  "start-hyprland",
                                  "gnome-keyring-d",
                                  "pipewire-pulse",
                                  "omarchy-hyprlan",
                                  "flatpak-session",
                                  "systemd-oomd",
                                  "systemd-resolve",
                                  "dbus-launch",
                                  "gcr-ssh-agent",
                                  "xdg-permission-"};
  if (p->sample.pid <= 1 || p->sample.pid == getpid() || p->uid != getuid() ||
      p->state == 'Z' || p->state == 'X')
    return true;
  for (size_t i = 0; i < sizeof session / sizeof *session; i++)
    if (!strcasecmp(p->name, session[i]))
      return true;
  return false;
}
static U eligibility(const Row *p) {
  U mask = p->windows ? 1u << PA_FOCUS : 0;
  if (p->group)
    return mask;
  mask |= 1u << PA_COPY_PID;
  if (p->uid == getuid())
    mask |= (1u << PA_COPY_CMD) | (1u << PA_OPEN_DIR);
  if (!protected(p)) {
    mask |= (1u << PA_TERM) | (1u << PA_KILL);
    mask |= 1u << (p->state == 'T' ? PA_RESUME : PA_STOP);
  }
  return mask;
}
static int by_pid(const void *a, const void *b) {
  pid_t p = *(const pid_t *)a, q = *(const pid_t *)b;
  return (p > q) - (p < q);
}
static Row *lookup(Row *rows, unsigned n, pid_t pid) {
  return n ? bsearch(&pid, rows, n, sizeof *rows, by_pid) : NULL;
}
static U rate(U current, U old, U scale, U elapsed) {
  if (current == NA || old == NA || current < old || !elapsed)
    return NA;
  return (U)((current - old) * (long double)scale * 1e9L / elapsed + 0.5L);
}
static void measure(Row *p, U elapsed, unsigned *cursor) {
  p->members = 1;
  p->cpu = NA;
  p->io = NA;
  p->pss = NA;
  Counter *old = NULL;
  if (before_count) {
    while (*cursor < before_count && before[*cursor].pid < p->sample.pid)
      (*cursor)++;
    if (*cursor < before_count && before[*cursor].pid == p->sample.pid)
      old = before + (*cursor)++;
    else if (*cursor == before_count || before[*cursor].pid > p->sample.pid)
      old = bsearch(&p->sample.pid, before, before_count, sizeof *before, by_pid);
  }
  if (old && old->start == p->sample.start) {
    p->sample.app = old->app;
    p->cpu = rate(p->sample.ticks, old->ticks, 1000, elapsed);
    if (p->cpu && p->cpu != NA) {
      if (!clk_tck_cache)
        clk_tck_cache = (U)sysconf(_SC_CLK_TCK);
      p->cpu = (p->cpu + clk_tck_cache / 2) / clk_tck_cache;
    }
    p->io = rate(p->sample.bytes, old->bytes, 1, elapsed);
    if (p->io != NA)
      p->io /= 1024;
  }
}
static void users(Row *rows, unsigned n) {
  struct stat st;
  bool have_passwd = stat("/etc/passwd", &st) == 0;
  if (!passwd_valid || !have_passwd || st.st_ino != passwd_ino ||
      st.st_mtim.tv_sec != passwd_mtime.tv_sec ||
      st.st_mtim.tv_nsec != passwd_mtime.tv_nsec) {
    user_filled = 0;
    passwd_valid = have_passwd;
    if (have_passwd) {
      passwd_ino = st.st_ino;
      passwd_mtime = st.st_mtim;
    }
  }
  FILE *fp = NULL;
  for (unsigned i = 0; i < n; i++) {
    Row *p = rows + i;
    unsigned j = 0;
    for (; j < user_filled; j++)
      if (user_cache[j].uid == p->uid)
        break;
    if (j < user_filled) {
      memcpy(p->user, user_cache[j].name, sizeof p->user);
      continue;
    }
    snprintf(p->user, sizeof p->user, "%u", p->uid);
    int read_err = 0;
    if (have_passwd && !fp)
      fp = fopen("/etc/passwd", "re");
    if (fp) {
      rewind(fp);
      char line[512];
      while (fgets(line, sizeof line, fp)) {
        char *q = strchr(line, ':');
        if (!q)
          continue;
        *q++ = 0;
        q = strchr(q, ':');
        if (!q)
          continue;
        if (strtoul(q + 1, NULL, 10) == p->uid) {
          copy(p->user, sizeof p->user, line);
          break;
        }
      }
      read_err = ferror(fp);
      if (read_err) {
        fclose(fp);
        fp = NULL;
      }
    }
    if ((!have_passwd || (fp && !read_err)) && user_filled < 64) {
      user_cache[user_filled].uid = p->uid;
      memcpy(user_cache[user_filled++].name, p->user, sizeof p->user);
    }
  }
  if (fp)
    fclose(fp);
}

static bool grow(Row **rows, unsigned *cap, unsigned need) {
  if (*cap >= need)
    return true;
  unsigned size = need + need / 2 + 64;
  Row *r = realloc(*rows, size * sizeof *r);
  if (!r)
    return false;
  *rows = r;
  *cap = size;
  return true;
}
static bool fd_pressure(void) { return errno == EMFILE || errno == ENFILE; }
static bool gather(Snapshot *s, U elapsed, unsigned *cap, bool cache) {
  DIR *dir = opendir("/proc");
  if (!dir)
    return false;
  if (cache && !slots) {
    struct rlimit files;
    if (!getrlimit(RLIMIT_NOFILE, &files)) {
      const unsigned max = sizeof handles / sizeof handles[0];
      slots = files.rlim_cur / 4 > max ? max : files.rlim_cur / 4;
    }
  }
  uid_t uid = getuid();
  bool sorted = true;
  unsigned cursor = 0;
  if (!*cap && !grow(&s->rows, cap, before_count ? before_count + 64 : 256))
    goto failed;
  int dfd = dirfd(dir);
  struct dirent *e;
  for (;;) {
    errno = 0;
    e = readdir(dir);
    if (!e) {
      if (errno)
        goto failed;
      break;
    }
    const char *dn = e->d_name;
    if (dn[0] < '0' || dn[0] > '9')
      continue;
    size_t len = 0;
    pid_t pid = 0;
    while (dn[len] >= '0' && dn[len] <= '9' && len < 16)
      pid = pid * 10 + (dn[len++] - '0');
    if (len >= 16 || dn[len])
      continue;
    if (!grow(&s->rows, cap, s->count + 1))
      goto failed;
    char path[32];
    memcpy(path, dn, len);
    memcpy(path + len, "/stat", 6);
    Handles temp = {0};
    Handles *h = &temp;
    for (unsigned j = 0; j < 8 && j < slots; j++) {
      Handles *slot = &handles[(pid + j) % slots];
      if (slot->pid == pid) {
        h = slot;
        break;
      }
      if (!slot->pid && h == &temp)
        h = slot;
    }
    Row *p = &s->rows[s->count];
    memset(p, 0, sizeof *p);
    bool kt = false;
    if (!h->pid || !read_stat(h->stat, p, dfd, path, h->kthread, &kt)) {
      retire(h);
      int fd = openat(dfd, path, O_RDONLY | O_CLOEXEC);
      if (fd < 0) {
        if (fd_pressure())
          goto failed;
        continue;
      }
      *h = (Handles){pid, fd, -1, false, false};
      if (!read_stat(fd, p, -1, NULL, false, &kt)) {
        retire(h);
        continue;
      }
    }
    h->kthread = kt;
    h->seen = true;
    memcpy(path + len, "/io", 4);
    if (p->uid != uid && h->io >= 0) {
      close(h->io);
      h->io = -1;
    }
    if (p->uid == uid) {
      errno = 0;
      p->sample.bytes = io_bytes(h, dfd, path);
      if (cache && p->sample.bytes == NA && fd_pressure()) {
        if (h == &temp)
          retire(h);
        errno = EMFILE;
        goto failed;
      }
    } else
      p->sample.bytes = NA;
    if (s->count && s->rows[s->count - 1].sample.pid > pid)
      sorted = false;
    measure(p, elapsed, &cursor);
    s->count++;
    if (h == &temp)
      retire(h);
  }
  closedir(dir);
  sweep();
  if (!sorted && s->count > 1)
    qsort(s->rows, s->count, sizeof(Row), by_pid);
  users(s->rows, s->count);
  return true;
failed:
  {
    int error = errno;
    closedir(dir);
    errno = error;
    return false;
  }
}
static void map_windows(Snapshot *s, bool reuse_reply, const char *pre_reply);
static bool group_rows(Snapshot *s, unsigned *cap);
static void collect_with_reply(const char *pre_reply) {
  Snapshot *s = calloc(1, sizeof *s);
  release(pending);
  pending = NULL;
  pending_ready = true;
  if (!s)
    goto failed;
  unsigned cap = 0;
  U t = ns();
  struct timespec mono;
  clock_gettime(CLOCK_MONOTONIC, &mono);
  U awake = (U)mono.tv_sec * 1000000000 + mono.tv_nsec;
  U dt = t - last_time;
  if (dt > awake - last_awake + 100000000ULL || dt > 15000000000ULL)
    dt = 0;
  if (!gather(s, dt, &cap, true)) {
    if (!fd_pressure())
      goto failed;
    clear_handles();
    s->count = 0;
    if (!gather(s, dt, &cap, false))
      goto failed;
  }
  unsigned n = s->count;
  s->raw_count = n;
  map_windows(s, true, pre_reply);
  if (!group_rows(s, &cap))
    goto failed;
  if (n > before_cap) {
    Counter *c = realloc(before, n * sizeof *c);
    if (!c) {
      free(before);
      before = NULL;
      before_cap = before_count = 0;
    } else {
      before = c;
      before_cap = n;
    }
  }
  if (before) {
    for (unsigned i = 0; i < n; i++)
      before[i] = s->rows[i].sample;
    before_count = n;
  }
  last_time = t;
  last_awake = awake;
  pending = s;
  return;
failed:
  release(s);
  clear_handles();
  free(before);
  before = NULL;
  before_count = before_cap = 0;
  last_time = last_awake = 0;
}
void proc_collect(void) { collect_with_reply(NULL); }

U vt_count(void) { return view ? view->count : 0; }
U vt_field(U i, U k, U j) {
  if (i >= vt_count())
    return 0;
  Row *p = view->rows + i;
  switch (k) {
  case PF_CPU:
    return p->cpu;
  case PF_CPU_PARTIAL:
    return p->cpu_partial && p->cpu != NA;
  case PF_KIB:
    return p->pss == NA ? p->rss : p->pss;
  case PF_IO:
    return p->io;
  case PF_PID:
    return p->sample.pid;
  case PF_MEMBERS:
    return p->members;
  case PF_WINDOWS:
    return p->windows;
  case PF_WS:
    return j < p->windows ? view->windows[p->first + j].workspace : 0;
  case PF_START:
    return p->sample.start;
  case PF_ADDRESS:
    return j < p->windows ? view->windows[p->first + j].address : 0;
  case PF_PARENT:
    return p->parent;
  case PF_ROOT:
    return p->root;
  case PF_GROUP:
    return p->group;
  case PF_PSS:
    return p->pss != NA;
  case PF_STATE:
    return p->state;
  case PF_ACTIONS:
    return eligibility(p);
  default:
    return 0;
  }
}
U vt_string(U i, U key, U j, uint8_t *out, size_t cap) {
  if (!cap)
    return 0;
  const char *str = "";
  if (key == PS_RESULT)
    str = message;
  else if (i < vt_count()) {
    Row *p = view->rows + i;
    if (key == PS_NAME)
      str = p->name;
    if (key == PS_USER)
      str = p->user;
    if (key == PS_TITLE && j < p->windows)
      str = view->windows[p->first + j].title;
    if (key == PS_ICON)
      str = p->windows ? view->windows[p->first].name : p->name;
  }
  size_t n = strnlen(str, cap);
  while (n && ((unsigned char)str[n] & 0xc0) == 0x80)
    n--;
  memcpy(out, str, n);
  if (n < cap)
    out[n] = 0;
  return n;
}
static U result(const char *text, bool ok) {
  message = text;
  return ok;
}
static U focus(const Row *p, U j);
static U user_action(const Row *p, int fd, U op);
U vt_action(U i, U j, U op) {
  if (i >= vt_count() || op > PA_OPEN_DIR)
    return result("Unavailable selection", false);
  Row *p = view->rows + i;
  if (!(eligibility(p) & (1u << op)))
    return result("Unavailable or protected", false);
  if (op == PA_FOCUS)
    return focus(p, j);
  int pin = pidfd_open(p->sample.pid, 0);
  if (pin < 0)
    return result("Cannot pin process. Refresh.", false);
  int fd = directory(p->sample.pid);
  Row live = {0};
  U ret;
  if (fd < 0 || !identity(fd, &live) || live.sample.start != p->sample.start ||
      live.uid != p->uid)
    ret = result("Process changed. Refresh.", false);
  else if (!(eligibility(&live) & (1u << op)))
    ret = result("Process changed or protected", false);
  else if (op >= PA_COPY_PID)
    ret = user_action(&live, fd, op);
  else {
    const int signals[] = {0, SIGTERM, SIGKILL, SIGSTOP, SIGCONT};
    ret = pidfd_send_signal(pin, signals[op], NULL, 0) == 0
              ? result("Signal sent", true)
              : result("Denied or process exited", false);
  }
  if (fd >= 0)
    close(fd);
  close(pin);
  return ret;
}
static U user_action(const Row *p, int dir, U op) {
  if (op == PA_OPEN_DIR) {
    char path[PATH_MAX];
    ssize_t n = readlinkat(dir, "exe", path, sizeof path);
    if (n < 1 || n >= (ssize_t)sizeof path || path[0] != '/')
      return result("Executable unavailable", false);
    path[n] = 0;
    char *end = strrchr(path, '/');
    if (!end)
      return result("Executable unavailable", false);
    end[1] = 0;
    char uri[3 * PATH_MAX + 8] = "file://";
    char *at = uri + 7;
    for (const unsigned char *c = (unsigned char *)path; *c; c++) {
      if (isalnum(*c) || strchr("-._~/", *c))
        *at++ = *c;
      else
        at += sprintf(at, "%%%02X", *c);
    }
    *at = 0;
    return SDL_OpenURL(uri) ? result("Opened location", true)
                            : result("Open location failed", false);
  }
  char text[65536];
  if (op == PA_COPY_PID)
    snprintf(text, sizeof text, "%d", p->sample.pid);
  else {
    ssize_t n = read_one(dir, "cmdline", text, sizeof text);
    if (n <= 0 || n == (ssize_t)sizeof text - 1)
      return result("Missing or oversized command line", false);
    for (ssize_t i = 0; i < n - 1; i++)
      if (!text[i])
        text[i] = ' ';
  }
  bool ok = SDL_SetClipboardText(text);
  explicit_bzero(text, sizeof text);
  return ok ? result("Copied", true) : result("Clipboard unavailable", false);
}

static int connect_hypr(const char *suffix) {
  const char *dir = getenv("XDG_RUNTIME_DIR"),
             *sig = getenv("HYPRLAND_INSTANCE_SIGNATURE");
  if (!dir || !sig || !*sig || strchr(sig, '/'))
    return -1;
  struct sockaddr_un addr = {.sun_family = AF_UNIX};
  int len = snprintf(addr.sun_path, sizeof addr.sun_path,
                     "%s/hypr/%s/.socket%s.sock", dir, sig, suffix);
  if (len < 0 || len >= (int)sizeof addr.sun_path)
    return -1;
  int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
  if (fd < 0)
    return -1;
  struct ucred peer;
  socklen_t size = sizeof peer;
  if (connect(fd, (void *)&addr, sizeof addr) ||
      getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &peer, &size) ||
      peer.uid != getuid()) {
    close(fd);
    return -1;
  }
  return fd;
}
// The stream may fragment records across multiple reads.
static struct {
  char prefix[48];
  size_t used;
  bool payload, focus, known;
  U address;
} decoder;
static bool event_changed(void) {
  char *key = decoder.prefix;
  key[decoder.used] = 0;
  if (decoder.focus) {
    char *value = key + strlen("activewindowv2>>");
    char *end;
    U address = strtoull(value, &end, 16);
    bool changed = !decoder.known || address != decoder.address;
    decoder.known = !*end;
    decoder.address = address;
    return changed || !decoder.known;
  }
  // Hyprland pairs activewindow (class and title) with activewindowv2
  // (address). Title-only updates reconcile on the normal process scan.
  if (!strcmp(key, "activewindow>>"))
    return !decoder.known;
  if (!strcmp(key, "windowtitle>>") || !strcmp(key, "windowtitlev2>>"))
    return false;
  return strstr(key, "window") || strstr(key, "workspace") ||
         strstr(key, "monitor") || !strncmp(key, "focusedmon", 10) ||
         !strncmp(key, "activespecial", 13) || !strcmp(key, "pin>>") ||
         !strcmp(key, "togglegroup>>") || !strcmp(key, "moveintogroup>>") ||
         !strcmp(key, "moveoutofgroup>>");
}
int proc_event_fd(void) {
  if (events < 0) {
    memset(&decoder, 0, sizeof decoder);
    events = connect_hypr("2");
  }
  return events;
}
int proc_changed(void) {
  char buf[8192];
  bool changed = false;
  if (events < 0)
    return 0;
  for (int i = 0; i < 16; i++) {
    ssize_t n = recv(events, buf, sizeof buf - 1, 0);
    if (n < 0 && (errno == EAGAIN || errno == EINTR))
      break;
    if (n <= 0) {
      close(events);
      events = -1;
      return 1;
    }
    for (ssize_t j = 0; j < n; j++) {
      if (buf[j] == '\n') {
        changed |= event_changed();
        decoder.used = 0;
        decoder.focus = decoder.payload = false;
      } else if ((!decoder.payload || decoder.focus) &&
                 decoder.used < sizeof decoder.prefix - 1) {
        decoder.prefix[decoder.used++] = buf[j];
        if (!decoder.payload && decoder.used >= 2 && buf[j] == '>' &&
            decoder.prefix[decoder.used - 2] == '>') {
          decoder.payload = true;
          decoder.prefix[decoder.used] = 0;
          decoder.focus = !strcmp(decoder.prefix, "activewindowv2>>");
        }
      }
    }
  }
  return changed;
}

static bool query_grow(const char *request, char **reply, size_t *cap,
                       size_t limit) {
  int fd = connect_hypr("");
  if (fd < 0)
    return false;
  if (!*reply || *cap < 65536) {
    size_t initial = limit < 65536 ? limit : 65536;
    char *buf = malloc(initial);
    if (!buf) {
      close(fd);
      return false;
    }
    free(*reply);
    *reply = buf;
    *cap = initial;
  }
  size_t len = strlen(request);
  bool complete = false;
  if (send(fd, request, len, MSG_NOSIGNAL) == (ssize_t)len) {
    U end = ns() + 80000000;
    size_t used = 0;
    while (used < limit - 1) {
      if (used + 1 >= *cap) {
        size_t next = *cap * 2;
        if (next > limit)
          next = limit;
        char *buf = realloc(*reply, next);
        if (!buf)
          break;
        *reply = buf;
        *cap = next;
      }
      U t = ns();
      if (t >= end)
        break;
      struct pollfd ready = {.fd = fd, .events = POLLIN};
      if (poll(&ready, 1, (end - t) / 1000000 + 1) <= 0)
        break;
      ssize_t n = recv(fd, *reply + used, *cap - 1 - used, 0);
      if (n < 0)
        break;
      if (!n) {
        complete = used > 0;
        break;
      }
      used += n;
    }
    (*reply)[used] = 0;
  }
  close(fd);
  return complete;
}
static bool query(const char *request, char *reply, size_t size) {
  int fd = connect_hypr("");
  if (fd < 0)
    return false;
  size_t len = strlen(request);
  bool complete = false;
  if (send(fd, request, len, MSG_NOSIGNAL) == (ssize_t)len) {
    U end = ns() + 80000000;
    size_t used = 0;
    while (used < size - 1) {
      U t = ns();
      if (t >= end)
        break;
      struct pollfd ready = {.fd = fd, .events = POLLIN};
      if (poll(&ready, 1, (end - t) / 1000000 + 1) <= 0)
        break;
      ssize_t n = recv(fd, reply + used, size - 1 - used, 0);
      if (n < 0)
        break;
      if (!n) {
        complete = used > 0;
        break;
      }
      used += n;
    }
    reply[used] = 0;
  }
  close(fd);
  return complete;
}
static U address(json_object *o) {
  const char *s = json_object_get_string(json_object_object_get(o, "address"));
  if (!s || strncmp(s, "0x", 2))
    return 0;
  char *tail;
  U addr = strtoull(s, &tail, 16);
  return *tail ? 0 : addr;
}
static int window_order(const void *x, const void *y) {
  const Window *a = x, *b = y;
  if (a->owner != b->owner)
    return (a->owner > b->owner) - (a->owner < b->owner);
  if (a->workspace != b->workspace)
    return (a->workspace > b->workspace) - (a->workspace < b->workspace);
  return (a->address > b->address) - (a->address < b->address);
}
static bool visible_window(json_object *obj) {
  json_object *mapped = json_object_object_get(obj, "mapped");
  json_object *hidden = json_object_object_get(obj, "hidden");
  return json_object_is_type(mapped, json_type_boolean) &&
         json_object_get_boolean(mapped) &&
         json_object_is_type(hidden, json_type_boolean) &&
         !json_object_get_boolean(hidden);
}
static bool same_windows(const Window *a, unsigned an, const Window *b,
                         unsigned bn) {
  if (an != bn)
    return false;
  for (unsigned i = 0; i < an; i++) {
    if (a[i].owner != b[i].owner || a[i].address != b[i].address ||
        a[i].workspace != b[i].workspace || strcmp(a[i].name, b[i].name) ||
        strcmp(a[i].title, b[i].title))
      return false;
  }
  return true;
}
static bool fetch_windows(Snapshot *s, bool mark_apps, bool *new_app,
                          bool reuse_reply, const char *pre_reply) {
  size_t limit = 1024 * 1024;
  char *local_reply = NULL;
  size_t local_cap = 0;
  char **reply_ptr = reuse_reply ? &worker_reply : &local_reply;
  size_t *cap_ptr = reuse_reply ? &worker_reply_cap : &local_cap;
  json_object *list = NULL;
  if (pre_reply) {
    list = json_tokener_parse(pre_reply);
  } else if (query_grow("j/clients", reply_ptr, cap_ptr, limit)) {
    list = json_tokener_parse(*reply_ptr);
  }
  if (!reuse_reply)
    free(local_reply);
  else if (mark_apps && worker_reply_cap > 65536) {
    free(worker_reply);
    worker_reply = NULL;
    worker_reply_cap = 0;
  }
  if (!json_object_is_type(list, json_type_array)) {
    if (list)
      json_object_put(list);
    return false;
  }
  size_t count = json_object_array_length(list);
  s->windows = count ? calloc(count, sizeof(Window)) : NULL;
  if (count && !s->windows) {
    json_object_put(list);
    return false;
  }
  for (size_t j = 0; j < count; j++) {
    json_object *obj = json_object_array_get_idx(list, j);
    Window *w = s->windows + s->window_count;
    w->owner = json_object_get_int(json_object_object_get(obj, "pid"));
    if (w->owner <= 1)
      continue;
    Row *p = lookup(s->rows, s->raw_count ? s->raw_count : s->count, w->owner);
    if (mark_apps) {
      if (p)
        p->sample.app = true;
    } else if (new_app && (!p || !p->sample.app)) {
      *new_app = true;
    }
    json_object *space = json_object_object_get(obj, "workspace");
    w->workspace = json_object_get_int(json_object_object_get(space, "id"));
    w->address = address(obj);
    if (!w->address || w->workspace <= 0 || !visible_window(obj))
      continue;
    copy(w->name, sizeof w->name,
         json_object_get_string(json_object_object_get(obj, "class")));
    copy(w->title, sizeof w->title,
         json_object_get_string(json_object_object_get(obj, "title")));
    s->window_count++;
  }
  json_object_put(list);
  if (s->window_count > 1)
    qsort(s->windows, s->window_count, sizeof(Window), window_order);
  return true;
}
static void map_windows(Snapshot *s, bool reuse_reply, const char *pre_reply) {
  if (!fetch_windows(s, true, NULL, reuse_reply, pre_reply))
    return;
  for (unsigned j = 0; j < s->window_count; j++) {
    Row *p = lookup(s->rows, s->count, s->windows[j].owner);
    if (!p)
      continue;
    if (!p->windows)
      p->first = j;
    p->windows++;
  }
}
int proc_refresh_windows(void) {
  if (!published) {
    proc_collect();
    return 1;
  }
  Snapshot probe = {.rows = published->rows, .raw_count = published->raw_count};
  bool new_app = false;
  bool ok = fetch_windows(&probe, false, &new_app, true, NULL);
  bool unchanged = ok && !new_app &&
                   same_windows(probe.windows, probe.window_count,
                                published->windows, published->window_count);
  free(probe.windows);
  if (unchanged) {
    if (worker_reply_cap > 65536) {
      free(worker_reply);
      worker_reply = NULL;
      worker_reply_cap = 0;
    }
    return 0;
  }
  collect_with_reply(ok ? worker_reply : NULL);
  return 1;
}
static bool same_identity(int dir, const Row *original) {
  Row fresh = {0};
  return dir >= 0 && identity(dir, &fresh) &&
         fresh.sample.start == original->sample.start &&
         fresh.uid == original->uid;
}
static U focus(const Row *p, U j) {
  if (j >= p->windows)
    return result("Missing window", false);
  const Window *w = view->windows + p->first + j;
  const Row *owner = lookup(view->rows, view->raw_count, w->owner);
  if (!owner)
    return result("Missing window owner", false);
  Snapshot current = {0};
  map_windows(&current, false, NULL);
  bool matched = false;
  for (unsigned k = 0; k < current.window_count; k++)
    if (!window_order(current.windows + k, w)) {
      matched = true;
      break;
    }
  free(current.windows);
  if (!matched)
    return result("Window changed. Refresh.", false);
  int fd = directory(w->owner);
  bool ok = same_identity(fd, owner);
  if (fd >= 0)
    close(fd);
  if (!ok)
    return result("Process changed. Refresh.", false);
  char cmd[128], reply[16384];
  snprintf(cmd, sizeof cmd,
           "dispatch hl.dsp.focus({ window = \"address:0x%" PRIx64 "\" })",
           w->address);
  if (!query(cmd, reply, sizeof reply) || strncmp(reply, "ok", 2))
    return result("Focus request failed", false);
  for (int retry = 0; retry < 4; retry++) {
    if (!query("j/activewindow", reply, sizeof reply))
      break;
    json_object *active = json_tokener_parse(reply);
    ok =
        active && address(active) == w->address &&
        visible_window(active) &&
        json_object_get_int(json_object_object_get(active, "pid")) ==
            w->owner &&
        json_object_get_int(json_object_object_get(
            json_object_object_get(active, "workspace"), "id")) == w->workspace;
    if (active)
      json_object_put(active);
    if (ok)
      return result("Focus verified", true);
    usleep(8000);
  }
  return result("Focus unverified", false);
}

static U total(U a, U b) { return a == NA || b == NA ? NA : a + b; }
static bool group_rows(Snapshot *s, unsigned *cap) {
  unsigned n = s->count;
  if (!n)
    return true;
  if (n > group_cap) {
    unsigned *g = realloc(group_scratch, n * sizeof *g);
    if (!g)
      return false;
    group_scratch = g;
    group_cap = n;
  }
  unsigned *group = group_scratch;
  memset(group, 0, n * sizeof *group);
  unsigned ng = 0;
  for (unsigned i = 0; i < n; i++)
    ng += s->rows[i].sample.app;
  if (!grow(&s->rows, cap, n + ng))
    return false;
  for (unsigned i = 0; i < n; i++) {
    Row *p = s->rows + i;
    if (!p->sample.app)
      continue;
    group[i] = s->count++;
    Row *g = s->rows + group[i];
    *g = *p;
    g->group = true;
    g->members = 0;
    g->root = p->sample.pid;
    g->cpu = NA;
    g->rss = g->pss = g->io = 0;
    if (p->windows && s->windows[p->first].name[0])
      copy(g->name, sizeof g->name, s->windows[p->first].name);
  }

  for (unsigned i = 0; i < n; i++) {
    Row *p = s->rows + i, *root = p;
    for (unsigned depth = 0; root && !root->sample.app && depth < 64; depth++) {
      root = lookup(s->rows, n, root->parent);
      if (root && (root->uid != p->uid || root->sample.start > p->sample.start))
        root = NULL;
    }
    if (!root || !root->sample.app)
      continue;
    Row *g = s->rows + group[root - s->rows];
    p->root = g->root;
    p->first = g->first;
    p->windows = g->windows;
    g->members++;
    if (p->cpu == NA)
      g->cpu_partial = true;
    else
      g->cpu = g->cpu == NA ? p->cpu : g->cpu + p->cpu;
    g->io = total(g->io, p->io);
    g->rss += p->rss;
  }
  // Budget small proportional-memory reads within the two-second scan.
  U deadline = ns() + 200000;
  uid_t my_uid = getuid();
  for (unsigned i = 0; i < n; i++) {
    Row *p = s->rows + i;
    if (!p->root)
      continue;
    Row *owner = lookup(s->rows, n, p->root);
    Row *g = s->rows + group[owner - s->rows];
    if (g->pss == NA)
      continue;
    if (p->uid == my_uid && g->rss < 128 * 1024 && ns() < deadline) {
      int dir = directory(p->sample.pid);
      if (same_identity(dir, p))
        p->pss = pss(dir);
      if (dir >= 0)
        close(dir);
    }
    g->pss = total(g->pss, p->pss);
  }
  return true;
}
