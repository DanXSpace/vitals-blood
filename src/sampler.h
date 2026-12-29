#pragma once
#include <stddef.h>
#include <stdint.h>
uint64_t vt_sample_text(uint64_t offset, uint64_t key, uint8_t *out,
                        size_t cap);
uint64_t vt_launch(uint64_t period_ms, uint64_t minutes);
void vt_visibility(uint64_t visible);
void vt_stop(void);
uint64_t vt_acquire(void);
uint64_t vt_recent(uint64_t key, uint64_t seconds_ago);
uint64_t vt_epoch(void);
uint64_t vt_sample(uint64_t offset, uint64_t key);
int vt_ready_fd(void);
void vt_ready_ack(void);
