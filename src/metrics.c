#include "metrics.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#ifndef METRICS_FIXTURE
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#endif
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef METRICS_FIXTURE
#define ROOT "."
#else
#define ROOT ""
#endif
#define NA UINT64_MAX
enum { MAX_CPU = 512, MAX_ROWS = 64, WIDTH = EVIDENCE_WIDTH };
typedef uint64_t U;
typedef struct {
  unsigned len;
  char line[MAX_ROWS][WIDTH];
} Page;
typedef struct {
  U value[M_COUNT], usage[MAX_CPU], mhz[MAX_CPU];
  unsigned core_id[MAX_CPU];
  Page page[PAGE_COUNT];
  Evidence labels;
  char battery[WIDTH];
  int valid;
} Snapshot;

static Snapshot staging, published, display;
#define V staging.value
const Evidence *metrics_evidence(void) { return &staging.labels; }
void metrics_publish(void) { published = staging; }
void metrics_acquire(void) { display = published; }
static U value(const Snapshot *s, U key, U index) {
  if (!s->valid || key >= M_COUNT)
    return NA;
  if (key == M_CORE_USE || key == M_CORE_MHZ || key == M_CORE_ID) {
    if (s->value[M_THREADS] == NA || index >= MAX_CPU ||
        index >= s->value[M_THREADS])
      return NA;
    if (key == M_CORE_ID)
      return s->core_id[index];
    return key == M_CORE_USE ? s->usage[index] : s->mhz[index];
  }
  return s->value[key];
}
U metric_staged(U key, U index) { return value(&staging, key, index); }
U metric_read(U key, U index) { return value(&display, key, index); }
U metric_text(U key, U index, uint8_t *out, size_t cap) {
  const char *s = NULL;
  if (!display.valid || !cap || !out)
    return 0;
  if (key < PAGE_COUNT && index < display.page[key].len)
    s = display.page[key].line[index];
  if (!index) {
    if (key == M_MAX_FS_USED)
      s = display.labels.mount;
    if (key == M_TEMP_ALARM)
      s = display.labels.alarm;
    if (key == M_BATTERY)
      s = display.battery;
  }
  if (!s)
    return 0;
  size_t n = strlen(s);
  if (n > cap)
    n = cap;
  for (size_t i = 0; i < n; i++)
    out[i] = s[i] < 32 || s[i] >= 127 ? '?' : s[i];
  return n;
}
static void row(unsigned page, const char *fmt, ...) {
  Page *p = &staging.page[page];
  if (p->len == MAX_ROWS)
    return;
  va_list ap;
  va_start(ap, fmt);
  char *text = p->line[p->len++];
  vsnprintf(text, WIDTH, fmt, ap);
  va_end(ap);
  for (unsigned char *s = (unsigned char *)text; *s; s++)
    if (*s < 32 || *s >= 127)
      *s = '?';
}
static int attribute(int fd, const char *name, char *dst, size_t cap) {
  int file = openat(fd, name, O_RDONLY | O_CLOEXEC);
  if (file < 0)
    return 0;
  ssize_t n = read(file, dst, cap - 1);
  close(file);
  if (n <= 0)
    return 0;
  dst[n] = 0;
  dst[strcspn(dst, "\r\n")] = 0;
  return dst[0] != 0;
}
static int line(char *s, int size, const char *path) {
  return attribute(AT_FDCWD, path, s, size);
}
static ssize_t read_all_fd(int fd, char *buf, size_t cap) {
  size_t total = 0;
  while (total + 1 < cap) {
    ssize_t n = pread(fd, buf + total, cap - 1 - total, (off_t)total);
    if (n < 0) {
      if (errno == EINTR)
        continue;
      return -1;
    }
    if (n == 0)
      break;
    total += (size_t)n;
  }
  buf[total] = 0;
  return (ssize_t)total;
}
#ifndef METRICS_FIXTURE
static int read_fd_line(int fd, char *dst, size_t cap) {
  if (fd < 0)
    return 0;
  ssize_t n = pread(fd, dst, cap - 1, 0);
  if (n <= 0)
    return 0;
  dst[n] = 0;
  dst[strcspn(dst, "\r\n")] = 0;
  return dst[0] != 0;
}
enum {
  FD_UPTIME,
  FD_STAT,
  FD_LOADAVG,
  FD_MEMINFO,
  FD_PSI_CPU,
  FD_PSI_MEM,
  FD_PSI_IO,
  FD_NET_DEV,
  FD_DISKSTATS,
  FD_COUNT
};
static int proc_fds[FD_COUNT] = {-1, -1, -1, -1, -1, -1, -1, -1, -1};
static int freq_fds[MAX_CPU];
static int freq_fds_init;
static int net_sock = -1;

static void close_fd(int *fd) {
  if (*fd >= 0) {
    close(*fd);
    *fd = -1;
  }
}
static ssize_t read_cached(int *fd, const char *path, char *buf, size_t cap) {
  if (*fd < 0)
    *fd = open(path, O_RDONLY | O_CLOEXEC);
  if (*fd < 0)
    return -1;
  ssize_t n = read_all_fd(*fd, buf, cap);
  if (n <= 0) {
    close_fd(fd);
    return -1;
  }
  return n;
}
static int line_cached(int slot, const char *path, char *buf, size_t cap) {
  ssize_t n = read_cached(&proc_fds[slot], path, buf, cap);
  if (n <= 0)
    return 0;
  buf[strcspn(buf, "\r\n")] = 0;
  return buf[0] != 0;
}
#else
static ssize_t read_file_buf(const char *path, char *buf, size_t cap) {
  int fd = open(path, O_RDONLY | O_CLOEXEC);
  if (fd < 0)
    return -1;
  ssize_t n = read_all_fd(fd, buf, cap);
  close(fd);
  return n;
}
#endif
static U num(const char *s) {
  if (!s || *s < '0' || *s > '9')
    return NA;
  errno = 0;
  char *end;
  U n = strtoull(s, &end, 10);
  if (errno || (*end && *end != ' ' && *end != '\n' && *end != '\t'))
    return NA;
  return n;
}
static U number(const char *path) {
  char s[80];
  return line(s, sizeof s, path) ? num(s) : NA;
}
static U ratio(U a, U b, U scale) {
  if (a == NA || b == NA || a > b || !b)
    return NA;
  return (U)(((__uint128_t)a * scale + b / 2) / b);
}
typedef struct {
  U total, idle;
  int present;
} Cpu;
static Cpu cpu[MAX_CPU + 1];
static void processors(void) {
  Page *p = &staging.page[PAGE_CPU];
  p->len = 0;
  U previous_threads = V[M_THREADS];
  V[M_CPU] = V[M_THREADS] = NA;
  char raw[32768];
#ifndef METRICS_FIXTURE
  if (!freq_fds_init) {
    for (unsigned j = 0; j < MAX_CPU; j++)
      freq_fds[j] = -1;
    freq_fds_init = 1;
  }
  ssize_t raw_len = read_cached(&proc_fds[FD_STAT], ROOT "/proc/stat", raw, sizeof raw);
#else
  ssize_t raw_len = read_file_buf(ROOT "/proc/stat", raw, sizeof raw);
#endif
  if (raw_len <= 0) {
    memset(cpu, 0, sizeof cpu);
    row(PAGE_CPU, "CPU counters unavailable");
    return;
  }
  unsigned count = 0;
  char *cursor = raw;
  while (*cursor && !strncmp(cursor, "cpu", 3)) {
    char *eol = strchr(cursor, '\n');
    if (eol)
      *eol = 0;
    int all = cursor[3] == ' ';
    char *s = cursor + 3;
    U id = all ? MAX_CPU : strtoull(s, &s, 10);
    if (!all && (id >= MAX_CPU || count >= MAX_CPU)) {
      if (!eol)
        break;
      cursor = eol + 1;
      continue;
    }
    Cpu cur = {0};
    unsigned fields = 0;
    for (; fields < 8; fields++) {
      char *end;
      U n = strtoull(s, &end, 10);
      if (s == end)
        break;
      cur.total += n;
      if (fields == 3 || fields == 4)
        cur.idle += n;
      s = end;
    }
    if (fields >= 4) {
      cur.present = 1;
      Cpu old = cpu[id];
      cpu[id] = cur;
      U use = NA;
      if (old.present && cur.total > old.total && cur.idle >= old.idle) {
        U idle = ratio(cur.idle - old.idle, cur.total - old.total, 100);
        if (idle != NA)
          use = 100 - idle;
      }
      if (all) {
        V[M_CPU] = use;
      } else {
        staging.core_id[count] = id;
        staging.usage[count] = use;
        U khz = NA;
#ifndef METRICS_FIXTURE
        char fbuf[64];
        if (freq_fds[id] < 0) {
          char path[128];
          snprintf(path, sizeof path,
                   ROOT "/sys/devices/system/cpu/cpu%lu/cpufreq/scaling_cur_freq",
                   id);
          freq_fds[id] = open(path, O_RDONLY | O_CLOEXEC);
        }
        if (read_fd_line(freq_fds[id], fbuf, sizeof fbuf))
          khz = num(fbuf);
        else
          close_fd(&freq_fds[id]);
#else
        char path[128];
        snprintf(path, sizeof path,
                 ROOT "/sys/devices/system/cpu/cpu%lu/cpufreq/scaling_cur_freq",
                 id);
        khz = number(path);
#endif
        staging.mhz[count] = khz == NA ? NA : khz / 1000;
        count++;
      }
    }
    if (!eol)
      break;
    cursor = eol + 1;
  }
  for (unsigned j = 0; j <= MAX_CPU; j++) {
    if (cpu[j].present == 2)
      cpu[j].present = 0;
    else if (cpu[j].present)
      cpu[j].present = 2;
  }
  V[M_THREADS] = count;
  static char cpu_model[WIDTH];
  if (previous_threads != count)
    cpu_model[0] = 0;
  char buf[512];
  FILE *f = cpu_model[0] ? NULL : fopen(ROOT "/proc/cpuinfo", "re");
  if (f) {
    while (fgets(buf, sizeof buf, f)) {
      char *model = strchr(buf, ':');
      if (model && !strncmp(buf, "model name", 10)) {
        buf[strcspn(buf, "\n")] = 0;
        snprintf(cpu_model, sizeof cpu_model, "%.*s", WIDTH - 1,
                 model + 1 + strspn(model + 1, " "));
        break;
      }
    }
    fclose(f);
  }
  if (cpu_model[0])
    row(PAGE_CPU, "%s", cpu_model);
  row(PAGE_CPU, "%u logical CPUs", count);
  char a[20], b[20], c[20];
#ifndef METRICS_FIXTURE
  int got_load = line_cached(FD_LOADAVG, ROOT "/proc/loadavg", buf, sizeof buf);
#else
  int got_load = line(buf, sizeof buf, ROOT "/proc/loadavg");
#endif
  if (got_load && sscanf(buf, "%19s %19s %19s", a, b, c) == 3)
    row(PAGE_CPU, "Load  1m %s   5m %s   15m %s", a, b, c);
}
static U mem_value(const char *s) {
  while (*s == ' ' || *s == '\t')
    s++;
  return num(s);
}
static void memory(void) {
  staging.page[PAGE_MEMORY].len = 0;
  V[M_TOTAL_KIB] = V[M_AVAILABLE_KIB] = V[M_CACHE_KIB] = V[M_SWAP_KIB] = NA;
  U free_swap = NA;
  char raw[8192];
#ifndef METRICS_FIXTURE
  ssize_t raw_len = read_cached(&proc_fds[FD_MEMINFO], ROOT "/proc/meminfo", raw, sizeof raw);
#else
  ssize_t raw_len = read_file_buf(ROOT "/proc/meminfo", raw, sizeof raw);
#endif
  if (raw_len > 0) {
    unsigned found = 0;
    char *cursor = raw;
    while (*cursor && found < 5) {
      char *eol = strchr(cursor, '\n');
      if (eol)
        *eol = 0;
      if (!strncmp(cursor, "MemTotal:", 9)) {
        V[M_TOTAL_KIB] = mem_value(cursor + 9);
        found++;
      } else if (!strncmp(cursor, "MemAvailable:", 13)) {
        V[M_AVAILABLE_KIB] = mem_value(cursor + 13);
        found++;
      } else if (!strncmp(cursor, "Cached:", 7)) {
        V[M_CACHE_KIB] = mem_value(cursor + 7);
        found++;
      } else if (!strncmp(cursor, "SwapTotal:", 10)) {
        V[M_SWAP_KIB] = mem_value(cursor + 10);
        found++;
      } else if (!strncmp(cursor, "SwapFree:", 9)) {
        free_swap = mem_value(cursor + 9);
        found++;
      }
      if (!eol)
        break;
      cursor = eol + 1;
    }
  }
  U total = V[M_TOTAL_KIB], avail = V[M_AVAILABLE_KIB], swap = V[M_SWAP_KIB];
  V[M_MEM_AVAILABLE_BP] = total != NA && total && avail <= total
                              ? (U)((__uint128_t)avail * 10000 / total)
                              : NA;
  V[M_MEMORY] =
      V[M_MEM_AVAILABLE_BP] == NA ? NA : ratio(total - avail, total, 100);
  V[M_SWAP_USED_KIB] = swap != NA && free_swap <= swap ? swap - free_swap : NA;
  if (total != NA)
    row(PAGE_MEMORY, "Total       %.2f GiB", total / 1048576.);
  if (V[M_MEMORY] != NA) {
    row(PAGE_MEMORY, "Used        %.2f GiB", (total - avail) / 1048576.);
    row(PAGE_MEMORY, "Available   %.2f GiB", avail / 1048576.);
  } else
    row(PAGE_MEMORY, "Available memory unavailable");
  if (V[M_CACHE_KIB] != NA)
    row(PAGE_MEMORY, "Cache       %.2f GiB", V[M_CACHE_KIB] / 1048576.);
  if (V[M_SWAP_USED_KIB] != NA)
    row(PAGE_MEMORY, "Swap        %.2f / %.2f GiB",
        V[M_SWAP_USED_KIB] / 1048576., swap / 1048576.);
}
static U psi_parse(const char *buf) {
  unsigned whole, frac;
  if (sscanf(buf, "some avg10=%u.%2u", &whole, &frac) != 2 || whole > 100)
    return NA;
  U p = whole * 100 + frac;
  return p <= 10000 ? p : NA;
}
#ifndef METRICS_FIXTURE
static U psi_slot(int slot, const char *path) {
  char buf[128];
  return line_cached(slot, path, buf, sizeof buf) ? psi_parse(buf) : NA;
}
#else
static U psi(const char *path) {
  char buf[128];
  return line(buf, sizeof buf, path) ? psi_parse(buf) : NA;
}
#endif
static void pressure(unsigned page, U n) {
  if (n != NA)
    row(page, "Stalls over 10s  %lu.%02lu%%", n / 100, n % 100);
  else
    row(page, "Pressure unavailable");
}
typedef struct {
  char name[48];
  U rx, tx, id;
} Counter;
typedef struct {
  Counter item[MAX_ROWS];
  unsigned n;
  U time;
} Counters;
static Counters net, disks;
static U rate(U n, U prev, U dt, U unit) {
  if (!dt || n < prev)
    return NA;
  __uint128_t v = (__uint128_t)(n - prev) * unit * 1000 / dt;
  return v >= NA ? NA : (U)v;
}
static void bytes(char *out, U n) {
  if (n == NA) {
    strcpy(out, "n/a");
    return;
  }
  const char units[] = "BKMGTPE";
  double size = n;
  unsigned i = 0;
  while (size >= 1024 && i < 6) {
    size /= 1024;
    i++;
  }
  snprintf(out, 24, "%.1f %c%s", size, units[i], i ? "iB" : "");
}
static U parse_u64(const char **sp) {
  const char *s = *sp;
  while (*s == ' ' || *s == '\t')
    s++;
  if (*s < '0' || *s > '9')
    return NA;
  U v = 0;
  while (*s >= '0' && *s <= '9')
    v = v * 10 + (U)(*s++ - '0');
  *sp = s;
  return v;
}
static void skip_cols(const char **sp, unsigned n) {
  const char *s = *sp;
  for (unsigned i = 0; i < n; i++) {
    while (*s == ' ' || *s == '\t')
      s++;
    while (*s && *s != ' ' && *s != '\t')
      s++;
  }
  *sp = s;
}
#ifndef METRICS_FIXTURE
typedef struct {
  char name[48];
  int fd;
} BlockDev;
static struct {
  BlockDev dev[MAX_ROWS];
  unsigned count;
  struct timespec mtime;
  int valid;
} block_cache;
static void block_cache_clear(void) {
  for (unsigned i = 0; i < block_cache.count; i++)
    close_fd(&block_cache.dev[i].fd);
  block_cache.count = 0;
  block_cache.valid = 0;
}
static void block_cache_refresh(void) {
  struct stat st;
  if (block_cache.valid && stat(ROOT "/sys/block", &st) == 0 &&
      st.st_mtim.tv_sec == block_cache.mtime.tv_sec &&
      st.st_mtim.tv_nsec == block_cache.mtime.tv_nsec)
    return;
  block_cache_clear();
  DIR *d = opendir(ROOT "/sys/block");
  if (d && stat(ROOT "/sys/block", &st) == 0) {
    block_cache.mtime = st.st_mtim;
    block_cache.valid = 1;
    struct dirent *e;
    while ((e = readdir(d)) && block_cache.count < MAX_ROWS) {
      size_t nlen = strlen(e->d_name);
      if (!nlen || e->d_name[0] == '.' || nlen >= sizeof block_cache.dev[0].name ||
          !strncmp(e->d_name, "dm-", 3) || !strncmp(e->d_name, "loop", 4) ||
          !strncmp(e->d_name, "md", 2) || !strncmp(e->d_name, "zram", 4))
        continue;
      char sub[96];
      memcpy(sub, e->d_name, nlen);
      memcpy(sub + nlen, "/diskseq", 9);
      int fd = openat(dirfd(d), sub, O_RDONLY | O_CLOEXEC);
      if (fd < 0)
        continue;
      BlockDev *b = &block_cache.dev[block_cache.count++];
      memcpy(b->name, e->d_name, nlen + 1);
      b->fd = fd;
    }
  }
  if (d)
    closedir(d);
}
static U block_diskseq(const char *name) {
  for (unsigned i = 0; i < block_cache.count; i++) {
    if (!strcmp(block_cache.dev[i].name, name)) {
      char val[64];
      if (read_fd_line(block_cache.dev[i].fd, val, sizeof val))
        return num(val);
      block_cache.valid = 0;
      return NA;
    }
  }
  return NA;
}
#endif
static void traffic(U now, int network) {
  Counters fresh = {.time = now};
  Counters *old = network ? &net : &disks;
  U dt = now > old->time ? now - old->time : 0;
  unsigned page = network ? PAGE_NETWORK : PAGE_DISK;
  unsigned key = network ? M_RX : M_READ_BPS;
  char raw[32768];
#ifndef METRICS_FIXTURE
  ssize_t raw_len = read_cached(&proc_fds[network ? FD_NET_DEV : FD_DISKSTATS],
                                network ? ROOT "/proc/net/dev"
                                        : ROOT "/proc/diskstats",
                                raw, sizeof raw);
  if (network && net_sock < 0)
    net_sock = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
  if (!network)
    block_cache_refresh();
#else
  ssize_t raw_len = read_file_buf(
      network ? ROOT "/proc/net/dev" : ROOT "/proc/diskstats", raw, sizeof raw);
#endif
  char path[192], rx[24], tx[24];
  U down = 0, up = 0, total_rx = 0, total_tx = 0;
  int valid = 1;
  char *cursor = raw_len > 0 ? raw : "";
  while (*cursor && fresh.n < MAX_ROWS) {
    char *eol = strchr(cursor, '\n');
    if (eol)
      *eol = 0;
    Counter *item = &fresh.item[fresh.n];
    int ok = 0;
    if (network) {
      char *colon = strchr(cursor, ':');
      if (colon) {
        const char *ns = cursor;
        while (*ns == ' ' || *ns == '\t')
          ns++;
        size_t nlen = (size_t)(colon - ns);
        if (nlen > 0 && nlen < sizeof item->name) {
          memcpy(item->name, ns, nlen);
          item->name[nlen] = 0;
          if (strcmp(item->name, "lo")) {
            const char *p = colon + 1;
            item->rx = parse_u64(&p);
            skip_cols(&p, 7);
            item->tx = parse_u64(&p);
            if (item->rx != NA && item->tx != NA) {
              ok = 1;
#ifndef METRICS_FIXTURE
              if (net_sock >= 0) {
                struct ifreq ifr;
                memset(&ifr, 0, sizeof ifr);
                snprintf(ifr.ifr_name, sizeof ifr.ifr_name, "%s", item->name);
                item->id = ioctl(net_sock, SIOCGIFINDEX, &ifr) == 0
                               ? (U)ifr.ifr_ifindex
                               : NA;
              } else {
                snprintf(path, sizeof path, ROOT "/sys/class/net/%s/ifindex",
                         item->name);
                item->id = number(path);
              }
#else
              snprintf(path, sizeof path, ROOT "/sys/class/net/%s/ifindex",
                       item->name);
              item->id = number(path);
#endif
            }
          }
        }
      }
    } else {
      const char *p = cursor;
      skip_cols(&p, 2);
      while (*p == ' ' || *p == '\t')
        p++;
      const char *ns = p;
      while (*p && *p != ' ' && *p != '\t')
        p++;
      size_t nlen = (size_t)(p - ns);
      if (nlen > 0 && nlen < sizeof item->name) {
        memcpy(item->name, ns, nlen);
        item->name[nlen] = 0;
        if (strncmp(item->name, "dm-", 3) && strncmp(item->name, "loop", 4) &&
            strncmp(item->name, "md", 2) && strncmp(item->name, "zram", 4)) {
          skip_cols(&p, 2);
          item->rx = parse_u64(&p);
          skip_cols(&p, 3);
          item->tx = parse_u64(&p);
          if (item->rx != NA && item->tx != NA) {
            ok = 1;
#ifndef METRICS_FIXTURE
            item->id = block_diskseq(item->name);
            (void)path;
#else
            snprintf(path, sizeof path, ROOT "/sys/block/%s/diskseq",
                     item->name);
            item->id = number(path);
#endif
          }
        }
      }
    }
    if (ok && item->id != NA) {
      fresh.n++;
      total_rx += item->rx;
      total_tx += item->tx;
      U r = NA, t = NA, unit = network ? 1 : 512;
      for (unsigned j = 0; j < old->n; j++) {
        Counter *last = &old->item[j];
        if (last->id == item->id && !strcmp(last->name, item->name)) {
          r = rate(item->rx, last->rx, dt, unit);
          t = rate(item->tx, last->tx, dt, unit);
          break;
        }
      }
      if (r == NA || t == NA)
        valid = 0;
      else {
        down += r;
        up += t;
      }
      bytes(rx, r);
      bytes(tx, t);
      if (network) {
        row(page, "%s   RX %s/s   TX %s/s", item->name, rx, tx);
        bytes(rx, item->rx);
        bytes(tx, item->tx);
        row(page, "Total   RX %s   TX %s", rx, tx);
      } else
        row(page, "%s   Read %s/s   Write %s/s", item->name, rx, tx);
    }
    if (!eol)
      break;
    cursor = eol + 1;
  }
  if (network && fresh.n) {
    bytes(rx, total_rx);
    bytes(tx, total_tx);
    row(page, "All interfaces   RX %s   TX %s", rx, tx);
  }
  if (!fresh.n)
    row(page, "%s unavailable", network ? "Interfaces" : "Disk counters");
  V[key] = valid && fresh.n ? down : NA;
  V[key + 1] = valid && fresh.n ? up : NA;
  *old = fresh;
}
#include <mntent.h>
#include <sys/statvfs.h>
static Page filesystems;
static int local_volume(struct mntent *entry) {
  if (hasmntopt(entry, "ro") || strncmp(entry->mnt_fsname, "/dev/", 5) ||
      !strcmp(entry->mnt_type, "tmpfs") ||
      !strncmp(entry->mnt_type, "fuse.", 5) ||
      !strncmp(entry->mnt_type, "nfs", 3))
    return 0;
#ifdef METRICS_FIXTURE
  return 1;
#else
  struct stat device;
  return !stat(entry->mnt_fsname, &device) && S_ISBLK(device.st_mode);
#endif
}
static void capacity(void) {
  filesystems.len = 0;
  staging.labels.mount[0] = 0;
  V[M_ROOT] = V[M_MAX_FS_USED] = V[M_ROOT_AVAILABLE] = V[M_MIN_FS_AVAILABLE] =
      NA;
  FILE *f = setmntent(ROOT "/proc/self/mounts", "r");
  if (!f)
    return;
  char buf[8192];
  struct mntent entry;
  while (getmntent_r(f, &entry, buf, sizeof buf)) {
    const char *mount = entry.mnt_dir;
    int root = !strcmp(mount, "/");
    int local = local_volume(&entry);
    if (!local && !root)
      continue;
    U total, free_blocks, available, block;
#ifdef METRICS_FIXTURE
    char stats[512];
    snprintf(stats, sizeof stats, ".%s/stats", mount);
    FILE *statfile = fopen(stats, "r");
    if (!statfile)
      continue;
    int ok = fscanf(statfile, "%lu %lu %lu %lu", &total, &free_blocks,
                    &available, &block);
    fclose(statfile);
    if (ok != 4)
      continue;
#else
    struct statvfs st;
    if (statvfs(mount, &st))
      continue;
    total = st.f_blocks;
    free_blocks = st.f_bfree;
    available = st.f_bavail;
    block = st.f_frsize;
#endif
    if (!total || free_blocks > total || available > total)
      continue;
    U used = ratio(total - free_blocks, total, 100),
      pct = (__uint128_t)available * 100 / total;
    if (root) {
      V[M_ROOT] = used;
      V[M_ROOT_AVAILABLE] = pct;
    }
    if (!local || !block)
      continue;
    if (V[M_MAX_FS_USED] == NA || used > V[M_MAX_FS_USED])
      V[M_MAX_FS_USED] = used;
    if (pct < V[M_MIN_FS_AVAILABLE]) {
      V[M_MIN_FS_AVAILABLE] = pct;
      snprintf(staging.labels.mount, WIDTH, "%.111s", mount);
    }
    char a[24], b[24];
    bytes(a, available * block);
    bytes(b, total * block);
    if (filesystems.len < MAX_ROWS)
      snprintf(filesystems.line[filesystems.len++], WIDTH,
               "%.38s   %lu%% used   %s of %s available", mount, used, a, b);
  }
  endmntent(f);
}

static U amount(int fd, const char *name) {
  char s[64];
  return attribute(fd, name, s, sizeof s) ? num(s) : NA;
}
static int subdirectory(DIR *d, const char *name) {
  return openat(dirfd(d), name, O_DIRECTORY | O_RDONLY | O_CLOEXEC);
}
static void battery(void) {
  V[M_BATTERY] = NA;
  staging.battery[0] = 0;
  DIR *d = opendir(ROOT "/sys/class/power_supply");
  if (!d)
    return;
  struct dirent *e;
  while ((e = readdir(d))) {
    if (*e->d_name == '.')
      continue;
    int fd = subdirectory(d, e->d_name);
    if (fd < 0)
      continue;
    char buf[48];
    int system =
        attribute(fd, "type", buf, sizeof buf) && !strcmp(buf, "Battery");
    if (system) {
      if (attribute(fd, "scope", buf, sizeof buf))
        system = !strcmp(buf, "System");
      else
        system = !strncmp(e->d_name, "BAT", 3);
    }
    if (system && amount(fd, "present") != 0) {
      U level = amount(fd, "capacity");
      if (level <= 100) {
        if (!attribute(fd, "status", buf, sizeof buf))
          strcpy(buf, "Unknown");
        V[M_BATTERY] = level;
        snprintf(staging.battery, WIDTH, "Battery %lu%%  %s", level, buf);
        close(fd);
        break;
      }
    }
    close(fd);
  }
  closedir(d);
}
static Page gpu_sensors;
static void gpu_row(const char *name, U n, U divisor, const char *unit) {
  if (n == NA || gpu_sensors.len == MAX_ROWS)
    return;
  snprintf(gpu_sensors.line[gpu_sensors.len++], WIDTH, "%s   %lu %s", name,
           n / divisor, unit);
}
typedef struct {
  ino_t chip;
  int channel;
  U refresh;
  char label[48];
  U limits[2];
  struct timespec modified[2];
  int limit_state[2];
} Probe;
static Probe probes[MAX_ROWS];

static void emit_temp(int fd, const char *chip, int channel, int gpu,
                      ino_t inode, U now, Probe *p, U temp) {
  char key[48];
  if (temp > 250000)
    return;
  int fresh =
      !inode || p->chip != inode || p->channel != channel || now >= p->refresh;
  if (fresh) {
    *p = (Probe){.chip = inode, .channel = channel, .refresh = now + 30000};
    p->limits[0] = p->limits[1] = NA;
    p->limit_state[0] = p->limit_state[1] = 1;
    snprintf(key, sizeof key, "temp%d_label", channel);
    if (!attribute(fd, key, p->label, sizeof p->label))
      snprintf(p->label, sizeof p->label, "temp%d", channel);
  }
  for (unsigned i = 0; i < 2; i++) {
    snprintf(key, sizeof key, "temp%d_%s", channel, i ? "crit" : "max");
    struct stat st;
#ifdef METRICS_FIXTURE
    if (strcmp(chip, "nvme"))
      p->limits[i] = amount(fd, key);
    else if (fstatat(fd, key, &st, 0))
      p->limits[i] = NA;
    else if (fresh || p->limits[i] == NA ||
             p->modified[i].tv_sec != st.st_mtim.tv_sec ||
             p->modified[i].tv_nsec != st.st_mtim.tv_nsec) {
      p->limits[i] = amount(fd, key);
      p->modified[i] = st.st_mtim;
    }
#else
    if (!fresh && p->limit_state[i] != 1)
      continue;
    if (fstatat(fd, key, &st, 0)) {
      p->limits[i] = NA;
      p->limit_state[i] = 0;
    } else if (fresh || p->limits[i] == NA ||
               p->modified[i].tv_sec != st.st_mtim.tv_sec ||
               p->modified[i].tv_nsec != st.st_mtim.tv_nsec) {
      p->limits[i] = amount(fd, key);
      p->modified[i] = st.st_mtim;
      p->limit_state[i] = (st.st_mode & 0222) ? 1 : 2;
    }
#endif
  }
  const char *label = p->label;
  U c = (temp + 500) / 1000;
  if (!strcmp(chip, "k10temp") || !strcmp(chip, "coretemp") ||
      !strcmp(chip, "zenpower") || !strcmp(chip, "cpu_thermal")) {
    if (V[M_CPU_C] == NA || V[M_CPU_C] < c)
      V[M_CPU_C] = c;
  }
  if (gpu) {
    if (channel == 1 || !strcmp(label, "edge"))
      V[M_GPU_C] = c;
    gpu_row(label, c, 1, "C");
  }
  U max = p->limits[0], crit = p->limits[1];
  if (!max || max > 250000)
    max = NA;
  if (!crit || crit > 250000)
    crit = NA;
  U level = temp >= crit ? 2 : temp >= max ? 1 : 0;
  if ((max != NA || crit != NA) &&
      (V[M_TEMP_ALARM] == NA || level > V[M_TEMP_ALARM])) {
    V[M_TEMP_ALARM] = level;
    if (level) {
      V[M_ALARM_C] = c;
      V[M_LIMIT_C] = ((level == 2 ? crit : max) + 500) / 1000;
      snprintf(staging.labels.sensor, sizeof staging.labels.sensor, "%lu/%d",
               (unsigned long)inode, channel);
      snprintf(staging.labels.alarm, WIDTH, "%.32s %.28s   %lu C / %lu C", chip,
               label, c, V[M_LIMIT_C]);
    }
  }
  row(PAGE_SENSORS, "%s  %s   %.1f C%s", chip, label, temp / 1000.,
      level == 2 ? "   Critical"
      : level    ? "   Warning"
                 : "");
}
#ifdef METRICS_FIXTURE
static void temperature(int fd, const char *chip, int channel, int gpu,
                        ino_t inode, U now, Probe *p) {
  char key[48];
  snprintf(key, sizeof key, "temp%d_input", channel);
  emit_temp(fd, chip, channel, gpu, inode, now, p, amount(fd, key));
}
#else
static U amount_fd(int fd) {
  char s[64];
  return read_fd_line(fd, s, sizeof s) ? num(s) : NA;
}
enum { MAX_HW_CHIPS = 24, MAX_HW_TEMPS = 16 };
typedef struct {
  int dir, status;
  int gpu;
  ino_t inode;
  char chip[48];
  unsigned ntemps;
  int channel[MAX_HW_TEMPS];
  int temp_fd[MAX_HW_TEMPS];
  int power_fd, fan_fd, freq1_fd, freq2_fd;
} HwChip;
static struct {
  HwChip chips[MAX_HW_CHIPS];
  unsigned count;
  struct timespec dir_mtime;
  U refresh;
  int valid;
} hw_cache;

static void hw_cache_clear(void) {
  for (unsigned i = 0; i < hw_cache.count; i++) {
    HwChip *c = &hw_cache.chips[i];
    close_fd(&c->dir);
    close_fd(&c->status);
    for (unsigned j = 0; j < c->ntemps; j++)
      close_fd(&c->temp_fd[j]);
    close_fd(&c->power_fd);
    close_fd(&c->fan_fd);
    close_fd(&c->freq1_fd);
    close_fd(&c->freq2_fd);
  }
  hw_cache.count = 0;
  hw_cache.valid = 0;
}

static void hw_cache_scan(U now) {
  hw_cache_clear();
  struct stat dst;
  if (stat(ROOT "/sys/class/hwmon", &dst))
    return;
  DIR *d = opendir(ROOT "/sys/class/hwmon");
  if (!d)
    return;
  hw_cache.dir_mtime = dst.st_mtim;
  hw_cache.refresh = now + 30000;
  hw_cache.valid = 1;
  struct dirent *e;
  int amd = 0;
  while ((e = readdir(d)) && hw_cache.count < MAX_HW_CHIPS) {
    if (strncmp(e->d_name, "hwmon", 5))
      continue;
    int dfd = subdirectory(d, e->d_name);
    if (dfd < 0)
      continue;
    char chip[48], power[48];
    if (!attribute(dfd, "name", chip, sizeof chip)) {
      close(dfd);
      continue;
    }
    int status_fd = openat(dfd, "device/power/runtime_status", O_RDONLY | O_CLOEXEC);
    if (read_fd_line(status_fd, power, sizeof power) &&
        !strcmp(power, "suspended")) {
      close_fd(&status_fd);
      close(dfd);
      continue;
    }
    int dupfd = fcntl(dfd, F_DUPFD_CLOEXEC, 0);
    DIR *hw = dupfd >= 0 ? fdopendir(dupfd) : NULL;
    if (!hw) {
      close_fd(&status_fd);
      close(dfd);
      continue;
    }
    HwChip *c = &hw_cache.chips[hw_cache.count++];
    *c = (HwChip){.dir = dfd,
                  .status = status_fd,
                  .gpu = !strcmp(chip, "amdgpu") && !amd,
                  .power_fd = -1,
                  .fan_fd = -1,
                  .freq1_fd = -1,
                  .freq2_fd = -1};
    snprintf(c->chip, sizeof c->chip, "%s", chip);
    struct stat st;
    c->inode = fstat(dfd, &st) ? 0 : st.st_ino;
    struct dirent *a;
    while ((a = readdir(hw))) {
      int ch, used = 0;
      if (c->ntemps < MAX_HW_TEMPS &&
          sscanf(a->d_name, "temp%d_input%n", &ch, &used) == 1 && used &&
          !a->d_name[used]) {
        int tfd = openat(dfd, a->d_name, O_RDONLY | O_CLOEXEC);
        if (tfd >= 0) {
          c->channel[c->ntemps] = ch;
          c->temp_fd[c->ntemps++] = tfd;
        }
      }
    }
    closedir(hw);
    if (c->gpu) {
      amd = 1;
      c->power_fd = openat(dfd, "power1_average", O_RDONLY | O_CLOEXEC);
      if (c->power_fd < 0)
        c->power_fd = openat(dfd, "power1_input", O_RDONLY | O_CLOEXEC);
      c->fan_fd = openat(dfd, "fan1_input", O_RDONLY | O_CLOEXEC);
      c->freq1_fd = openat(dfd, "freq1_input", O_RDONLY | O_CLOEXEC);
      c->freq2_fd = openat(dfd, "freq2_input", O_RDONLY | O_CLOEXEC);
      if (hw_cache.count > 1) {
        HwChip gpu_chip = *c;
        *c = hw_cache.chips[0];
        hw_cache.chips[0] = gpu_chip;
      }
    }
  }
  closedir(d);
}
#endif
static void sensors(U now) {
  staging.page[PAGE_SENSORS].len = gpu_sensors.len = 0;
  staging.labels.alarm[0] = staging.labels.sensor[0] = 0;
  V[M_GPU_C] = V[M_CPU_C] = V[M_TEMP_ALARM] = V[M_ALARM_C] = V[M_LIMIT_C] = NA;
#ifdef METRICS_FIXTURE
  DIR *d = opendir(ROOT "/sys/class/hwmon");
  struct dirent *e;
  int amd = 0;
  unsigned next = 0;
  while (d && (e = readdir(d))) {
    if (strncmp(e->d_name, "hwmon", 5))
      continue;
    DIR *hw = fdopendir(subdirectory(d, e->d_name));
    if (!hw)
      continue;
    int fd = dirfd(hw);
    char chip[48], power[48];
    if (!attribute(fd, "name", chip, sizeof chip)) {
      closedir(hw);
      continue;
    }
    if (attribute(fd, "device/power/runtime_status", power, sizeof power) &&
        !strcmp(power, "suspended")) {
      closedir(hw);
      continue;
    }
    int gpu = !strcmp(chip, "amdgpu") && !amd;
    struct stat st;
    ino_t inode = fstat(fd, &st) ? 0 : st.st_ino;
    struct dirent *a;
    while ((a = readdir(hw))) {
      int channel, used = 0;
      if (sscanf(a->d_name, "temp%d_input%n", &channel, &used) == 1 && used &&
          !a->d_name[used]) {
        Probe local = {0};
        temperature(fd, chip, channel, gpu, inode, now,
                    next < MAX_ROWS ? &probes[next++] : &local);
      }
    }
    if (gpu) {
      amd = 1;
      U watts = amount(fd, "power1_average");
      if (watts == NA)
        watts = amount(fd, "power1_input");
      gpu_row("Power", watts, 1000000, "W");
      gpu_row("Fan", amount(fd, "fan1_input"), 1, "RPM");
      gpu_row("Core clock", amount(fd, "freq1_input"), 1000000, "MHz");
      gpu_row("Memory clock", amount(fd, "freq2_input"), 1000000, "MHz");
    }
    closedir(hw);
  }
  if (d)
    closedir(d);
#else
  struct stat dst;
  if (!hw_cache.valid || now >= hw_cache.refresh ||
      stat(ROOT "/sys/class/hwmon", &dst) ||
      dst.st_mtim.tv_sec != hw_cache.dir_mtime.tv_sec ||
      dst.st_mtim.tv_nsec != hw_cache.dir_mtime.tv_nsec)
    hw_cache_scan(now);
  unsigned next = 0;
  int stale = 0;
  for (unsigned i = 0; i < hw_cache.count; i++) {
    HwChip *c = &hw_cache.chips[i];
    char power[48];
    if (c->status >= 0 && read_fd_line(c->status, power, sizeof power) &&
        !strcmp(power, "suspended")) {
      stale = 1;
      continue;
    }
    for (unsigned j = 0; j < c->ntemps; j++) {
      U temp = amount_fd(c->temp_fd[j]);
      if (temp == NA) {
        stale = 1;
        continue;
      }
      Probe local = {0};
      emit_temp(c->dir, c->chip, c->channel[j], c->gpu, c->inode, now,
                next < MAX_ROWS ? &probes[next++] : &local, temp);
    }
    if (c->gpu) {
      gpu_row("Power", amount_fd(c->power_fd), 1000000, "W");
      gpu_row("Fan", amount_fd(c->fan_fd), 1, "RPM");
      gpu_row("Core clock", amount_fd(c->freq1_fd), 1000000, "MHz");
      gpu_row("Memory clock", amount_fd(c->freq2_fd), 1000000, "MHz");
    }
  }
  if (stale)
    hw_cache.valid = 0;
#endif
  if (staging.battery[0])
    row(PAGE_SENSORS, "%s", staging.battery);
  if (!staging.page[PAGE_SENSORS].len)
    row(PAGE_SENSORS, "No readable hardware sensors");
}
#ifndef METRICS_FIXTURE
static struct {
  int card, status, busy, vram_used, vram_total;
  struct timespec dir_mtime;
  int valid;
} gpu_cache = {.status = -1, .busy = -1, .vram_used = -1, .vram_total = -1};

static void gpu_cache_clear(void) {
  close_fd(&gpu_cache.status);
  close_fd(&gpu_cache.busy);
  close_fd(&gpu_cache.vram_used);
  close_fd(&gpu_cache.vram_total);
  gpu_cache.valid = 0;
}
#endif
static void graphics(void) {
  staging.page[PAGE_GPU].len = 0;
  V[M_GPU] = NA;
#ifndef METRICS_FIXTURE
  struct stat dst;
  if (gpu_cache.valid && stat(ROOT "/sys/class/drm", &dst) == 0 &&
      dst.st_mtim.tv_sec == gpu_cache.dir_mtime.tv_sec &&
      dst.st_mtim.tv_nsec == gpu_cache.dir_mtime.tv_nsec) {
    char status[32];
    if (gpu_cache.status >= 0 &&
        read_fd_line(gpu_cache.status, status, sizeof status) &&
        !strcmp(status, "suspended")) {
      gpu_cache_clear();
    } else {
      U busy = amount_fd(gpu_cache.busy);
      U used_bytes = amount_fd(gpu_cache.vram_used);
      U total = amount_fd(gpu_cache.vram_total);
      if ((gpu_cache.busy < 0 || busy != NA) &&
          (gpu_cache.vram_used < 0 || used_bytes != NA)) {
        if (busy <= 100)
          V[M_GPU] = busy;
        row(PAGE_GPU, "AMD GPU   card%d", gpu_cache.card);
        if (busy <= 100)
          row(PAGE_GPU, "Activity   %lu%%", busy);
        else
          row(PAGE_GPU, "Activity unavailable");
        if (total != NA && used_bytes <= total)
          row(PAGE_GPU, "VRAM   %.2f / %.2f GiB", used_bytes / 1073741824.,
              total / 1073741824.);
        return;
      }
      gpu_cache_clear();
    }
  }
  gpu_cache_clear();
#endif
  DIR *d = opendir(ROOT "/sys/class/drm");
  struct dirent *e;
  while (d && (e = readdir(d))) {
    int card, used = 0;
    char vendor[32], status[32];
    if (sscanf(e->d_name, "card%d%n", &card, &used) != 1 || e->d_name[used])
      continue;
    int fd = subdirectory(d, e->d_name);
    if (fd < 0)
      continue;
    if (!attribute(fd, "device/vendor", vendor, sizeof vendor) ||
        strcmp(vendor, "0x1002")) {
      close(fd);
      continue;
    }
    if (attribute(fd, "device/power/runtime_status", status, sizeof status) &&
        !strcmp(status, "suspended")) {
      close(fd);
      continue;
    }
#ifndef METRICS_FIXTURE
    struct stat drm_st;
    if (stat(ROOT "/sys/class/drm", &drm_st) == 0) {
      gpu_cache.card = card;
      gpu_cache.dir_mtime = drm_st.st_mtim;
      gpu_cache.status = openat(fd, "device/power/runtime_status", O_RDONLY | O_CLOEXEC);
      gpu_cache.busy = openat(fd, "device/gpu_busy_percent", O_RDONLY | O_CLOEXEC);
      gpu_cache.vram_used = openat(fd, "device/mem_info_vram_used", O_RDONLY | O_CLOEXEC);
      gpu_cache.vram_total = openat(fd, "device/mem_info_vram_total", O_RDONLY | O_CLOEXEC);
      gpu_cache.valid = 1;
    }
    U busy = gpu_cache.valid ? amount_fd(gpu_cache.busy)
                             : amount(fd, "device/gpu_busy_percent");
    U used_bytes = gpu_cache.valid ? amount_fd(gpu_cache.vram_used)
                                   : amount(fd, "device/mem_info_vram_used");
    U total = gpu_cache.valid ? amount_fd(gpu_cache.vram_total)
                              : amount(fd, "device/mem_info_vram_total");
#else
    U busy = amount(fd, "device/gpu_busy_percent");
    U used_bytes = amount(fd, "device/mem_info_vram_used");
    U total = amount(fd, "device/mem_info_vram_total");
#endif
    if (busy <= 100)
      V[M_GPU] = busy;
    row(PAGE_GPU, "AMD GPU   card%d", card);
    if (busy <= 100)
      row(PAGE_GPU, "Activity   %lu%%", busy);
    else
      row(PAGE_GPU, "Activity unavailable");
    if (total != NA && used_bytes <= total)
      row(PAGE_GPU, "VRAM   %.2f / %.2f GiB", used_bytes / 1073741824.,
          total / 1073741824.);
    close(fd);
    break;
  }
  if (d)
    closedir(d);
}

void metrics_collect(U now_ms, int reset) {
  static U mounts, thermals, charge;
  if (reset || !staging.valid) {
    memset(cpu, 0, sizeof cpu);
    memset(V, 255, sizeof V);
    net.n = disks.n = 0;
    mounts = thermals = charge = 0;
    memset(probes, 0, sizeof probes);
#ifndef METRICS_FIXTURE
    for (unsigned j = 0; j < FD_COUNT; j++)
      close_fd(&proc_fds[j]);
    if (freq_fds_init) {
      for (unsigned j = 0; j < MAX_CPU; j++)
        close_fd(&freq_fds[j]);
    }
    close_fd(&net_sock);
    block_cache_clear();
    hw_cache_clear();
    gpu_cache_clear();
#endif
  }
  char buf[64];
  V[M_UPTIME] = NA;
#ifndef METRICS_FIXTURE
  if (line_cached(FD_UPTIME, ROOT "/proc/uptime", buf, sizeof buf)) {
#else
  if (line(buf, sizeof buf, ROOT "/proc/uptime")) {
#endif
    buf[strcspn(buf, ".")] = 0;
    V[M_UPTIME] = num(buf);
  }
  processors();
  memory();
#ifndef METRICS_FIXTURE
  V[M_CPU_PSI] = psi_slot(FD_PSI_CPU, ROOT "/proc/pressure/cpu");
  V[M_MEM_PSI] = psi_slot(FD_PSI_MEM, ROOT "/proc/pressure/memory");
  V[M_IO_PSI] = psi_slot(FD_PSI_IO, ROOT "/proc/pressure/io");
#else
  V[M_CPU_PSI] = psi(ROOT "/proc/pressure/cpu");
  V[M_MEM_PSI] = psi(ROOT "/proc/pressure/memory");
  V[M_IO_PSI] = psi(ROOT "/proc/pressure/io");
#endif
  pressure(PAGE_CPU, V[M_CPU_PSI]);
  pressure(PAGE_MEMORY, V[M_MEM_PSI]);
  if (now_ms >= mounts) {
    capacity();
    mounts = now_ms + 30000;
  }
  staging.page[PAGE_DISK].len = staging.page[PAGE_NETWORK].len = 0;
  traffic(now_ms, 1);
  traffic(now_ms, 0);
  pressure(PAGE_DISK, V[M_IO_PSI]);
  for (unsigned i = 0; i < filesystems.len; i++)
    row(PAGE_DISK, "%s", filesystems.line[i]);
  if (now_ms >= charge) {
    battery();
    charge = now_ms + 5000;
  }
  graphics();
  if (now_ms >= thermals) {
    sensors(now_ms);
    thermals = now_ms + 2000;
  }
  if (!staging.page[PAGE_GPU].len)
    row(PAGE_GPU, "No active AMD GPU available");
  else
    for (unsigned i = 0; i < gpu_sensors.len; i++)
      row(PAGE_GPU, "%s", gpu_sensors.line[i]);
  if (V[M_CPU_C] != NA)
    row(PAGE_CPU, "Temperature   %lu C", V[M_CPU_C]);
  staging.valid = 1;
}
