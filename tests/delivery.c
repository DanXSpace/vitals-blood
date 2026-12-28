#include "../src/metrics.h"
#include "../src/sampler.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/eventfd.h>
#include <time.h>
#include <unistd.h>
static _Atomic unsigned ticks, suspend_ms, resets;
int __real_clock_gettime(clockid_t, struct timespec *);
int __wrap_clock_gettime(clockid_t id, struct timespec *t) {
  int rc = __real_clock_gettime(id, t);
  if (!rc && id == CLOCK_BOOTTIME) {
    t->tv_nsec += suspend_ms * 1000000L;
    t->tv_sec += t->tv_nsec / 1000000000;
    t->tv_nsec %= 1000000000;
  }
  return rc;
}
static unsigned staged, ready, visible;
void metrics_collect(uint64_t ms, int reset) {
  if (reset)
    resets++;
  staged = ++ticks;
}
const Evidence *metrics_evidence(void) {
  static Evidence labels;
  snprintf(labels.mount, sizeof labels.mount, "/data%u", staged);
  snprintf(labels.alarm, sizeof labels.alarm, "temp%u", staged);
  return &labels;
}
void metrics_publish(void) { ready = staged; }
void metrics_acquire(void) { visible = ready; }
void metrics_shutdown(void) {}
uint64_t metric_staged(uint64_t key, uint64_t index) { return staged; }
void proc_collect(void) {}
void proc_shutdown(void) {}
void proc_acquire(void) {}
void proc_publish(void) {}
static int events = -1;
int proc_event_fd(void) { return events; }
int proc_changed(void) {
  eventfd_t v;
  assert(eventfd_read(events, &v) == 0);
  return 1;
}
static uint64_t ms(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
static uint64_t await_update(void) {
  uint64_t until = ms() + 1500;
  for (;;) {
    uint64_t update = vt_acquire();
    if (update)
      return update;
    assert(ms() < until);
    usleep(5000);
  }
}
static void event_between_samples(void) {
  events = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
  assert(events >= 0 && vt_launch(1000, 15));
  assert(await_update() == 2);
  uint64_t first = vt_epoch();
  usleep(500000);
  assert(eventfd_write(events, 1) == 0);
  assert(await_update() == 2 && vt_epoch() == first);
  assert(await_update() == 1 && vt_epoch() > first);
  assert(await_update() == 2 && vt_epoch() >= first + 2000);
  vt_stop();
  close(events);
}
int main(void) {
  assert(vt_launch(250, 15));
  for (int i = 0; i < 100 && !vt_acquire(); i++)
    usleep(10000);
  assert(visible == 1);
  usleep(1060000);
  assert(visible == 1 && ticks >= 5);
  assert(vt_acquire() && visible == ticks);
  assert(vt_recent(0, 0) == visible && vt_recent(0, 1) == visible - 4);
  assert(vt_recent(0, 30) == UINT64_MAX);
  uint8_t text[32] = {0};
  assert(vt_sample_text(visible - 1, M_MAX_FS_USED, text, sizeof text) == 6);
  assert(text[5] == '1');
  assert(vt_sample_text(visible - 2, M_TEMP_ALARM, text, sizeof text) == 5);
  assert(text[4] == '2');
  assert(!vt_sample_text(visible, M_TEMP_ALARM, text, sizeof text));
  assert(resets == 1);
  suspend_ms = 200;
  for (int i = 0; i < 80 && resets == 1; i++)
    usleep(10000);
  assert(resets == 2);
  vt_visibility(0);
  usleep(20000);
  uint64_t t = ms();
  vt_stop();
  vt_stop();
  assert(ms() - t < 250);
  event_between_samples();
  puts("bounded delivery, history during pause and prompt shutdown passed");
}
