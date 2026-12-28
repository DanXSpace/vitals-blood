// SPDX-License-Identifier: MIT
// Standalone sampler timing probe. Distinguish CPU spent by the process
// from wall time blocked in the kernel waiting for hardware.
#include "../metrics.h"
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static double us(clockid_t id) {
  struct timespec t;
  clock_gettime(id, &t);
  return t.tv_sec * 1e6 + t.tv_nsec / 1e3;
}
int main(void) {
  puts("sample\tphase\tcpu_us\twall_us\tsensor_rows");
  for (int i = 0; i < 13; i++) {
    double c = us(CLOCK_PROCESS_CPUTIME_ID), w = us(CLOCK_MONOTONIC);
    metrics_collect((uint64_t)(w / 1000), i == 0);
    metrics_publish();
    metrics_acquire();
    if (metric_read(M_MEMORY, 0) == UINT64_MAX ||
        metric_read(M_THREADS, 0) == UINT64_MAX)
      return 1;
    uint8_t row[160];
    int n = 0;
    while (metric_text(PAGE_SENSORS, n, row, sizeof row))
      n++;
    printf("%d\t%s\t%.0f\t%.0f\t%d\n", i,
           i == 0  ? "cold"
           : i % 2 ? "activity"
                   : "thermal",
           us(CLOCK_PROCESS_CPUTIME_ID) - c, us(CLOCK_MONOTONIC) - w, n);
    fflush(stdout);
    usleep(1010000);
  }
}
