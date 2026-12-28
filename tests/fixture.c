#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint64_t U;
#if __has_include("recorded.h")
#include "recorded.h"
#define RECORDING 1
#endif
static char *events, *token, status[100];
static int first = 1, frame;
U vt_start(void) {
  events = strdup(getenv("EVENTS"));
  token = strtok(events, ",");
  return 1;
}
void vt_finish(void) { free(events); }
void vt_present(void) {}
void vt_visibility(U a) {}
void vt_stop(void) {}
void vt_zoom(U a) {}
void vt_typing(U a) {}
void vt_box(U a, U b, U c, U d, U e) {}
void vt_plot(U a, U b, U c, U d, U e, const U *f, size_t n, U g) {}
U vt_event(U ms) {
  if (!token)
    return 1;
  U e = strtoull(token, 0, 10);
  token = strtok(NULL, ",");
  return e;
}
U vt_begin(void) {
  ++frame;
  if (getenv("BUSY") && frame >= 4 && frame <= 6)
    return 0;
  puts("FRAME");
  return atoi(getenv("WIDTH"));
}
U vt_height(void) { return atoi(getenv("HEIGHT")); }
U vt_input(uint8_t *b, size_t n) {
  if (getenv("VITALS_TEST_QUERY"))
    return snprintf((char *)b, n, "%s", getenv("VITALS_TEST_QUERY"));
  return snprintf((char *)b, n, "browser cpu:>10 mem:>1GiB workspace:3");
}
U vt_launch(U a, U b) { return 1; }
U vt_acquire(void) {
  int yes = first;
  first = 0;
  return getenv("PRESSURE") || getenv("ALERT") || getenv("LOW") ||
                 getenv("GONE") || getenv("STRESS")
             ? 2
             : yes;
}
static U sample_time(U tick) {
#ifdef RECORDING
  return trace[tick < sizeof trace / sizeof *trace ? tick : tick-1][0];
#endif
  return 85000 + tick * 1000 + (getenv("GAP") && tick >= 15 ? 60000 : 0);
}
U vt_epoch(void) { return sample_time(frame); }
U vt_recent(U a, U b) { return b % 101; }
U metric_read(U k, U i) {
#ifdef RECORDING
  const U *row = trace[frame < sizeof trace / sizeof *trace ? frame : frame-1];
  if (k == 0) return row[1];
  if (k >= 8 && k <= 10) return row[k-6];
  if (k == 27) return row[5];
  if (k == 21) return UINT64_MAX;
  if (k == 26) return 50;
#endif
  const char *a = getenv("ALERT");
  if (a && k == 26 && *a == 'e')
    return frame < 20 ? 8 : frame < 35 || frame >= 55 ? 3 : 45;
  if (a && k == 26 && *a != 't')
    return *a == 's' ? (frame < 20 ? 8 : 7) : (frame < 20 ? 3 : 45);
  if (a && k == 21 && *a == 't')
    return frame < 10 || !strcmp(a, "two-sensors");
  const char *q = getenv("PRESSURE");
  if (q) {
    if (k == 0)
      return 97;
    if (k == 8)
      return *q == 'c' ? 700 : 0;
    if (k == 9)
      return *q == 'm' && frame < 13 ? 240 : 0;
    if (k == 10)
      return *q == 'i' ? 800 : 0;
    if (k == 27)
      return frame < 13 ? 420 : 4800;
    if (k == 21)
      return UINT64_MAX;
  }
  if (k == 0 && getenv("CORE"))
    return 6;
  if (k == 26 && getenv("GAP") && frame >= 30 && frame < 46)
    return 50;
  return k == 26   ? (getenv("LOW") ? 3 : 50)
         : k == 17 ? 16
         : k == 0  ? 33
         : k == 1  ? 38
         : k == 21 ? 0
         : k == 11 ? 31457280
         : k == 7  ? 1800
                   : 0;
}
U metric_text(U k, U i, uint8_t *b, size_t n) {
  const char *a = getenv("ALERT");
  if (a && *a == 'e' && k == 20)
    return snprintf((char *)b, n, "/data");
  if (a && k == 20)
    return snprintf((char *)b, n, "%s", frame < 20 ? "/data" : "/home");
  if (a && k == 31)
    return snprintf((char *)b, n, "%s", frame < 10 ? "10/1" : "11/1");
  if (a && k == 21 && (frame < 10 || !strcmp(a, "two-sensors")))
    return snprintf((char *)b, n, "k10temp Tctl   %d C / 95 C", 96 + frame);
  return i || k > 5 ? 0 : snprintf((char *)b, n, "Detail %lu", k);
}
U vt_count(void) {
  return getenv("TREE")                 ? 5
         : getenv("STRESS")             ? 1000
         : getenv("GONE") && frame >= 2 ? 2
                                        : 3;
}
U vt_field(U i, U k, U j) {
  if (k == 0 && getenv("CORE"))
    return 2000;
  U v[] = {i == 2 ? 15 : 360,
           i == 2 ? 100 : 4194304,
           0,
           i == 2 ? 55 : 42,
           1,
           i == 2 ? 0 : getenv("EXCLUSIVE") ? 1 : 2,
           j ? 3 : 1,
           123,
           10 + j,
           1,
           i == 2 ? 0 : 42,
           i == 0,
           1,
           83,
           i == 0 ? 1 : 255,
           i == 0 && getenv("PARTIAL")};
  if (getenv("TREE") && i > 2) {
    if (k == 10)
      return 42;
    if (k == 9)
      return i == 3 ? 1004 : 42;
  }
  if (i > 2) {
    if (k == 3)
      return i + 1000;
    if (k == 10 || k == 5)
      return 0;
  }
  return v[k];
}
U vt_string(U i, U k, U j, uint8_t *b, size_t n) {
  if (getenv("TREE") && k == 0 && i > 2)
    return snprintf((char *)b, n, "%s", i == 3 ? "Child" : "Parent");
  return snprintf((char *)b, n, "%s",
                  k == 3   ? status
                  : k == 1 ? "alex"
                  : k == 2 ? (j ? "Editor" : "News")
                  : i == 2 ? "Other"
                           : "Browser");
}
U vt_action(U i, U j, U op) {
  printf("ACTION %lu\n", op);
  if (!op && j == 1)
    strcpy(status, "Focus verified");
  else
    snprintf(status, 100, "Sent %lu", op);
  return 1;
}
void vt_text(U x, U y, U size, U c, const uint8_t *t, size_t n) {
  printf("%.*s\n", (int)n, t);
}
void vt_icon(U x, U y, U n, U c, const uint8_t *b, size_t l) {}
void vt_guard(void) {}
U vt_seen(void) { return 1; }
U vt_sample_text(U offset, U key, uint8_t *b, size_t n) {
  if (offset > frame)
    return 0;
  frame -= offset;
  U count = metric_text(key, 0, b, n);
  frame += offset;
  return count;
}
U vt_sample(U offset, U key) {
  if (offset > frame)
    return key == 99 ? 0 : UINT64_MAX;
  frame -= offset;
  U value = key == 99 ? sample_time(frame) : metric_read(key, 0);
  frame += offset;
  return value;
}
