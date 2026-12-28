#include "../processes.h"
#include <assert.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static double cpu_ms(void) {
  struct timespec t;
  clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
  return (double)t.tv_sec * 1000 + t.tv_nsec / 1e6;
}
int main(void) {
  for (int sample = 0; sample < 8; sample++) {
    double start = cpu_ms();
    proc_collect();
    proc_publish();
    proc_acquire();
    double cost = cpu_ms() - start;
    size_t raw = 0, groups = 0, ready = 0, io = 0;
    for (uint64_t i = 0; i < vt_count(); i++) {
      assert(vt_field(i, PF_PID, 0) > 0);
      if (vt_field(i, PF_GROUP, 0)) {
        groups++;
        continue;
      }
      raw++;
      if (vt_field(i, PF_CPU, 0) != UINT64_MAX)
        ready++;
      if (vt_field(i, PF_IO, 0) != UINT64_MAX)
        io++;
    }
    assert(raw > 0 && (!sample || ready > raw / 2));
    printf("%d: %.3f ms, %zu raw %zu groups %zu ready %zu io\n", sample, cost,
           raw, groups, ready, io);
    fflush(stdout);
    if (sample < 7)
      sleep(2);
  }
  proc_shutdown();
}
