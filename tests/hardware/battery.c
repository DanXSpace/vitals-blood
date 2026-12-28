#include "../../src/metrics.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
int main(void) {
  if (getuid() == 0 || access("/exercise", F_OK))
    return 1;
  metrics_collect(1000, 1);
  metrics_publish();
  metrics_acquire();
  uint8_t text[128] = {0};
  metric_text(M_BATTERY, 0, text, sizeof text - 1);
  printf("ACPI [%s]\n", text);
  return metric_read(M_BATTERY, 0) != 62 ||
         !strstr((char *)text, "Discharging");
}
