#include "../metrics.h"
#include <stdio.h>
#include <unistd.h>
int main(void) {
  metrics_collect(0, 1);
  sleep(1);
  metrics_collect(1000, 0);
  metrics_publish();
  metrics_acquire();
  for (int i = 0; i < M_COUNT; i++)
    printf("%d %lu\n", i, metric_read(i, 0));
  for (int i = 0; i < PAGE_COUNT; i++) {
    for (unsigned n = 0;; n++) {
      uint8_t data[120];
      size_t count = metric_text(i, n, data, sizeof(data) - 1);
      if (!count)
        break;
      data[count] = 0;
      puts((char *)data);
    }
  }
}
