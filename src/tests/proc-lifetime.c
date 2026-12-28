#define _GNU_SOURCE
#include "../processes.h"
#include <assert.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <time.h>
#include <unistd.h>

static int sleep_sec;
int __real_clock_gettime(clockid_t clock, struct timespec *value);
int __wrap_clock_gettime(clockid_t clock, struct timespec *value) {
  int result = __real_clock_gettime(clock, value);
  if (!result && clock == CLOCK_BOOTTIME)
    value->tv_sec += sleep_sec;
  return result;
}
static int open_count(void) {
  DIR *fd = opendir("/proc/self/fd");
  int count = 0;
  while (readdir(fd))
    count++;
  closedir(fd);
  return count;
}
static uint64_t update(void) {
  proc_collect();
  proc_publish();
  proc_acquire();
  for (uint64_t i = 0; i < vt_count(); i++) {
    if (vt_field(i, PF_PID, 0) == (uint64_t)getpid() &&
        !vt_field(i, PF_GROUP, 0))
      return i;
  }
  assert(0);
}
int main(void) {
  unsetenv("HYPRLAND_INSTANCE_SIGNATURE");
  int baseline = open_count();
  for (int i = 0; i < 3; i++) {
    assert(vt_field(update(), PF_CPU, 0) == UINT64_MAX);
    char name[32];
    snprintf(name, sizeof name, "new ) task %d", i);
    assert(!prctl(PR_SET_NAME, name));
    uint64_t row = update();
    assert(vt_field(row, PF_CPU, 0) != UINT64_MAX);
    uint8_t actual[32];
    vt_string(row, PS_NAME, 0, actual, sizeof actual);
    assert(!strcmp(name, (char *)actual));
    sleep_sec += 2;
    row = update();
    assert(vt_field(row, PF_CPU, 0) == UINT64_MAX);
    assert(vt_field(row, PF_IO, 0) == UINT64_MAX);
    assert(vt_field(update(), PF_CPU, 0) != UINT64_MAX);
    proc_shutdown();
    assert(open_count() == baseline);
  }
  puts("ok: fresh reads, resume rebaseline and restart descriptor cleanup");
}
