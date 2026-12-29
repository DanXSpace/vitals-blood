#pragma once
#include <stddef.h>
#include <stdint.h>

// Worker owns collection and event notification. The caller serializes publish
// and acquire on its snapshot mutex. Shutdown requires both loops stopped.
void proc_collect(void);
int proc_refresh_windows(void);
void proc_publish(void);
void proc_acquire(void);
int proc_event_fd(void);
int proc_changed(void);
void proc_shutdown(void);

// UI owns its acquired snapshot until its next acquire. Keep it pinned during
// inspection, confirmation and action. Index both raw rows and group summaries.
uint64_t vt_count(void);
enum process_field {
  PF_CPU,
  PF_KIB,
  PF_IO,
  PF_PID,
  PF_MEMBERS,
  PF_WINDOWS,
  PF_WS,
  PF_START,
  PF_ADDRESS,
  PF_PARENT,
  PF_ROOT,
  PF_GROUP,
  PF_PSS,
  PF_STATE,
  PF_ACTIONS,
  PF_CPU_PARTIAL // Group CPU covers only members with a baseline.
};
enum process_string { PS_NAME, PS_USER, PS_TITLE, PS_RESULT, PS_ICON };
enum process_op {
  PA_FOCUS,
  PA_TERM,
  PA_KILL,
  PA_STOP,
  PA_RESUME,
  PA_COPY_PID,
  PA_COPY_CMD,
  PA_OPEN_DIR
};
// CPU is in tenths of a logical CPU percent, I/O in KiB/s. UINT64_MAX
// means unavailable. Root zero identifies an unassigned raw process.
// Action eligibility is bit (1 << op). Signal operations only accept raw rows.
uint64_t vt_field(uint64_t row, uint64_t field, uint64_t window);
uint64_t vt_string(uint64_t row, uint64_t field, uint64_t window, uint8_t *out,
                   size_t capacity);
uint64_t vt_action(uint64_t row, uint64_t window, uint64_t op);
