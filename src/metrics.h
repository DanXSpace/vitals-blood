#ifndef VITALS_METRICS_H
#define VITALS_METRICS_H
#include <stddef.h>
#include <stdint.h>

// Worker owns staging. Publish and acquire take place inside the same
// caller-owned mutex.
enum { EVIDENCE_WIDTH = 112 };
typedef struct {
  char mount[EVIDENCE_WIDTH], alarm[EVIDENCE_WIDTH], sensor[40];
} Evidence;
const Evidence *metrics_evidence(void);
void metrics_collect(uint64_t now_ms, int reset);
void metrics_publish(void);
void metrics_acquire(void);
void metrics_shutdown(void);
uint64_t metric_staged(uint64_t key, uint64_t index);
uint64_t metric_read(uint64_t key, uint64_t index);
uint64_t metric_text(uint64_t key, uint64_t index, uint8_t *out, size_t cap);

enum metric_key {
  M_CPU,
  M_MEMORY,
  M_GPU,
  M_ROOT,
  M_RX,
  M_TX,
  M_CPU_C,
  M_UPTIME,
  M_CPU_PSI,
  M_MEM_PSI,
  M_IO_PSI,
  M_TOTAL_KIB,
  M_AVAILABLE_KIB,
  M_CACHE_KIB,
  M_SWAP_USED_KIB,
  M_SWAP_KIB,
  M_GPU_C,
  M_THREADS,
  M_CORE_USE,
  M_CORE_MHZ,
  M_MAX_FS_USED,
  M_TEMP_ALARM,
  M_BATTERY,
  M_READ_BPS,
  M_WRITE_BPS,
  M_ROOT_AVAILABLE,
  M_MIN_FS_AVAILABLE,
  M_MEM_AVAILABLE_BP,
  M_ALARM_C,
  M_LIMIT_C,
  M_CORE_ID,
  M_ALARM_SOURCE,
  M_COUNT
};
enum metric_page {
  PAGE_CPU,
  PAGE_MEMORY,
  PAGE_GPU,
  PAGE_DISK,
  PAGE_NETWORK,
  PAGE_SENSORS,
  PAGE_COUNT
};
#endif
