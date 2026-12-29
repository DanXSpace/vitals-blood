// One worker writes staging. Only publication and copying a complete view take
// the lock.
#define _GNU_SOURCE
#include "sampler.h"
#include "metrics.h"
#ifndef DELIVERY_FIXTURE
#include "processes.h"
#else
void proc_collect(void), proc_publish(void), proc_acquire(void),
    proc_shutdown(void);
int proc_event_fd(void), proc_changed(void);
static int proc_refresh_windows(void) {
  proc_collect();
  return 1;
}
#endif
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>

enum { CAP = 3602, CHANNELS = 6 };
typedef struct {
  uint64_t when, values[CHANNELS + 6];
} Sample;
typedef struct {
  Sample data[CAP];
  unsigned head, count;
} History;
static History ring, view;
// Consecutive samples share one label set. A new set can only evict
// labels after at least CAP newer samples have displaced their last use.
static Evidence evidence[CAP];
static uint16_t label_slot[CAP];
static unsigned current_slot;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t worker;
static int wake = -1, ready = -1;
static _Atomic int quitting, visible, ready_pending;
static uint64_t period, span;
static unsigned long published, shown, ring_samples, view_samples;
static int has_processes;
static uint64_t clock_ms(clockid_t id) {
  struct timespec t;
  clock_gettime(id, &t);
  return (uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
static void *collect(void *unused) {
  uint64_t due = 0, last = 0, next_proc = 0, lastproc = 0;
  uint64_t last_awake = 0;
  int was_visible = 1, changed = 0;
  while (!quitting) {
    uint64_t now = clock_ms(CLOCK_BOOTTIME);
    int active = visible;
    if (active != was_visible) {
      // Reset baselines on return and do not poll all tasks immediately after
      // hiding.
      due = next_proc = active ? 0 : now + 15000;
      changed = 0;
      last = 0;
    }
    was_visible = active;
    uint64_t step = active ? period : 15000;
    if (now >= next_proc || now >= due ||
        (changed && active && now >= lastproc + 250)) {
      int sample = now + 10 >= due;
      int regular_scan = now + 10 >= next_proc;
      int event_scan =
          !regular_scan && changed && active && now >= lastproc + 250;
      int scan = 0;
      Sample point = {.when = now};
      if (sample) {
        uint64_t awake = clock_ms(CLOCK_MONOTONIC);
        // BOOTTIME includes suspend. MONOTONIC measures only awake time.
        int resumed = last && now - last > awake - last_awake + 10;
        metrics_collect(now, !last || resumed || now - last > step * 2 + 100);
        last_awake = awake;
        for (unsigned i = 0; i < CHANNELS; i++)
          point.values[i] = metric_staged(i, 0);
        static const unsigned keys[] = {8, 9, 10, 21, 26, 27};
        for (unsigned i = 0; i < 6; i++)
          point.values[CHANNELS + i] = metric_staged(keys[i], 0);
        last = now;
        due = now + step;
      }
      if (regular_scan) {
        proc_collect();
        scan = 1;
        next_proc = now + (active ? 2000 : 15000);
        lastproc = now;
        changed = 0;
      } else if (event_scan) {
        if (proc_refresh_windows()) {
          scan = 1;
          next_proc = now + 2000;
          if (!sample && period == 1000)
            next_proc = due + period;
        }
        lastproc = now;
        changed = 0;
      }
      if (quitting)
        break;
      if (sample || scan) {
        pthread_mutex_lock(&lock);
        if (sample) {
          metrics_publish();
          ring.data[ring.head] = point;
          const Evidence *labels = metrics_evidence();
          if (memcmp(labels, &evidence[current_slot], sizeof *labels)) {
            current_slot = (current_slot + 1) % CAP;
            evidence[current_slot] = *labels;
          }
          label_slot[ring.head] = current_slot;
          ring.head = (ring.head + 1) % CAP;
          if (ring.count < CAP)
            ring.count++;
          ring_samples++;
          while (ring.count &&
                 now - ring.data[(ring.head + CAP - ring.count) % CAP].when >
                     span)
            ring.count--;
        }
        if (scan) {
          proc_publish();
          has_processes = 1;
        }
        published++;
        pthread_mutex_unlock(&lock);
        if (ready >= 0 && !atomic_exchange(&ready_pending, 1)) {
          uint64_t v = 1;
          (void)write(ready, &v, sizeof v);
        }
      }
    }
    int fd = active ? proc_event_fd() : -1;
    struct pollfd fds[] = {{wake, POLLIN, 0}, {fd, POLLIN, 0}};
    now = clock_ms(CLOCK_BOOTTIME);
    uint64_t until = due < next_proc ? due : next_proc;
    if (changed && active && lastproc + 250 < until)
      until = lastproc + 250;
    int res = poll(fds, 2, until > now ? (int)(until - now) : 0);
    if (res > 0 && fds[0].revents) {
      uint64_t v;
      (void)read(wake, &v, sizeof v);
    }
    if (res > 0 && fds[1].revents && proc_changed())
      changed = 1;
  }
  return NULL;
}
static unsigned sampler_open_fds(void) {
  DIR *d = opendir("/proc/self/fd");
  if (!d)
    return UINT_MAX;
  unsigned n = 0;
  struct dirent *e;
  while ((e = readdir(d)))
    if (e->d_name[0] >= '0' && e->d_name[0] <= '9')
      n++;
  closedir(d);
  return n > 0 ? n - 1 : 0;
}
uint64_t vt_launch(uint64_t ms, uint64_t minutes) {
  if (wake >= 0)
    return 0;
  if (ms < 250 || ms > 10000 || minutes == 0 || minutes > 15)
    return 0;
  period = ms;
  span = minutes * 60000;
  visible = 1;
  quitting = 0;
  ready_pending = 0;
  ring.count = ring.head = view.count = view.head = 0;
  published = shown = ring_samples = view_samples = has_processes = 0;
  wake = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
  if (wake < 0)
    return 0;
  ready = -1;
  struct rlimit rl;
  unsigned used = sampler_open_fds();
  if (getrlimit(RLIMIT_NOFILE, &rl) == 0 && rl.rlim_cur >= 128 &&
      used < rl.rlim_cur && rl.rlim_cur - used >= 64)
    ready = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
  if (pthread_create(&worker, NULL, collect, NULL)) {
    if (ready >= 0) {
      close(ready);
      ready = -1;
    }
    close(wake);
    wake = -1;
    return 0;
  }
  return 1;
}
int vt_ready_fd(void) { return ready; }
void vt_ready_ack(void) {
  if (ready < 0)
    return;
  uint64_t v;
  (void)read(ready, &v, sizeof v);
  atomic_store(&ready_pending, 0);
}
static void notify(void) {
  if (wake < 0)
    return;
  uint64_t v = 1;
  (void)write(wake, &v, sizeof v);
}
void vt_visibility(uint64_t v) {
  visible = !!v;
  notify();
}
void vt_stop(void) {
  if (wake < 0)
    return;
  quitting = 1;
  notify();
  pthread_join(worker, NULL);
  proc_shutdown();
  metrics_shutdown();
  if (ready >= 0) {
    close(ready);
    ready = -1;
  }
  close(wake);
  wake = -1;
}
uint64_t vt_acquire(void) {
  pthread_mutex_lock(&lock);
  if (!published || shown == published) {
    pthread_mutex_unlock(&lock);
    return 0;
  }
  metrics_acquire();
  int update = has_processes ? 2 : 1;
  if (has_processes) {
    proc_acquire();
    has_processes = 0;
  }
  unsigned long added = ring_samples - view_samples;
  unsigned copy = added < ring.count ? (unsigned)added : ring.count;
  view.head = ring.head;
  view.count = ring.count;
  for (unsigned i = 0; i < copy; i++) {
    unsigned k = (view.head + CAP - 1 - i) % CAP;
    view.data[k] = ring.data[k];
  }
  view_samples = ring_samples;
  shown = published;
  pthread_mutex_unlock(&lock);
  return update;
}
static Sample *back(unsigned n) {
  return &view.data[(view.head + CAP - 1 - n) % CAP];
}
uint64_t vt_epoch(void) { return view.count ? back(0)->when : 0; }
uint64_t vt_recent(uint64_t key, uint64_t seconds) {
  if (!view.count || key >= CHANNELS || seconds > 900 ||
      seconds * 1000 > vt_epoch())
    return UINT64_MAX;
  uint64_t t = vt_epoch() - seconds * 1000;
  unsigned l = 0, r = view.count;
  while (l < r) {
    unsigned m = (l + r) / 2;
    if (back(m)->when > t)
      l = m + 1;
    else
      r = m;
  }
  if (l && (l == view.count || back(l - 1)->when - t < t - back(l)->when))
    l--;
  if (l == view.count)
    return UINT64_MAX;
  Sample *p = back(l);
  uint64_t offset = p->when > t ? p->when - t : t - p->when;
  if (offset > period / 2 + 80)
    return UINT64_MAX;
  return p->values[key];
}
// Keep labels out of the full history copy. A wrapped slot must never
// supply evidence for a different observation.
uint64_t vt_sample_text(uint64_t offset, uint64_t key, uint8_t *out,
                        size_t cap) {
  if (!out || offset >= view.count ||
      (key != M_MAX_FS_USED && key != M_TEMP_ALARM && key != M_ALARM_SOURCE))
    return 0;
  unsigned i = (view.head + CAP - 1 - offset) % CAP;
  size_t n = 0;
  pthread_mutex_lock(&lock);
  if (ring.data[i].when == view.data[i].when) {
    const Evidence *labels = &evidence[label_slot[i]];
    const char *s = key == M_MAX_FS_USED  ? labels->mount
                    : key == M_TEMP_ALARM ? labels->alarm
                                          : labels->sensor;
    while (n < cap && s[n]) {
      out[n] = s[n] < 32 || s[n] >= 127 ? '?' : s[n];
      n++;
    }
  }
  pthread_mutex_unlock(&lock);
  return n;
}
// Replay unseen samples when a frozen view rejoins the live stream.
uint64_t vt_sample(uint64_t offset, uint64_t key) {
  if (offset >= view.count)
    return key == 99 ? 0 : UINT64_MAX;
  Sample *p = back(offset);
  if (key == 99)
    return p->when;
  if (key == 0)
    return p->values[0];
  unsigned i = key == 21               ? 3
               : key == 26             ? 4
               : key == 27             ? 5
               : key >= 8 && key <= 10 ? key - 8
                                       : 6;
  return i < 6 ? p->values[CHANNELS + i] : UINT64_MAX;
}
