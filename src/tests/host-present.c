// Compiled into a temporary copy only. Observe commits in the real drawing
// path.
#define vt_start native_start
#define vt_present native_present
#define vt_finish native_finish
#define vt_event native_event
#include "native.inc"
#undef vt_start
#undef vt_present
#undef vt_finish
#undef vt_event
#include "presentation.h"
#include "presentation.inc"
#include <time.h>

typedef struct {
  U hash, visible;
  int width;
  bool timed;
} Sample;
static struct wp_presentation *clock_source;
static uint32_t domain = UINT32_MAX;
static Sample samples[8192];
static U start, first;
static struct wl_callback *pacer;
static void next_frame(void *data, struct wl_callback *callback,
                       uint32_t time) {
  (void)data;
  (void)time;
  wl_callback_destroy(callback);
  pacer = NULL;
}
static int submitted, events, lost, received;
static int flags;

static void clock_type(void *data, struct wp_presentation *p, uint32_t id) {
  (void)data;
  (void)p;
  domain = id;
}
static void bind_feedback(void *d, struct wl_registry *r, uint32_t name,
                          const char *iface, uint32_t version) {
  (void)d;
  (void)version;
  if (!strcmp(iface, "wp_presentation")) {
    clock_source = wl_registry_bind(r, name, &wp_presentation_interface, 1);
    static const struct wp_presentation_listener listener = {clock_type};
    wp_presentation_add_listener(clock_source, &listener, NULL);
  }
}
static void output(void *d, struct wp_presentation_feedback *f,
                   struct wl_output *o) {
  (void)d;
  (void)f;
  (void)o;
}
static void presented(void *data, struct wp_presentation_feedback *f,
                      uint32_t sec_hi, uint32_t sec_lo, uint32_t ns,
                      uint32_t refresh, uint32_t seq_hi, uint32_t seq_lo,
                      uint32_t kind) {
  (void)refresh;
  (void)seq_hi;
  (void)seq_lo;
  Sample *sample = data;
  sample->visible = (((U)sec_hi << 32) | sec_lo) * 1000000000 + ns;
  if (!first)
    first = sample->visible;
  flags |= kind;
  received++;
  wp_presentation_feedback_destroy(f);
}
static void discarded(void *data, struct wp_presentation_feedback *f) {
  (void)data;
  lost++;
  wp_presentation_feedback_destroy(f);
}
U vt_start(void) {
  if (!native_start())
    return 0;
  static const struct wl_registry_listener reg = {bind_feedback, removed};
  struct wl_registry *r = wl_display_get_registry(host.display);
  wl_registry_add_listener(r, &reg, NULL);
  wl_display_roundtrip(host.display);
  wl_registry_destroy(r);
  if (!clock_source) {
    fprintf(stderr, "INCONCLUSIVE: no presentation feedback from compositor\n");
    exit(77);
  }
  start = SDL_GetTicks();
  return 1;
}
static bool timed(U ms) { return ms >= 500 && ms < 3500; }
void vt_present(void) {
  if (!host.drawing)
    return;
  if (submitted == 8192)
    abort();
  Frame *fr = host.drawing;
  Sample *s = samples + submitted++;
  s->width = fr->width;
  s->timed = timed(SDL_GetTicks() - start);
  if (s->timed && (submitted == 1 || !samples[submitted - 2].timed))
    fprintf(stderr, "tile pixels=%dx%d\n", fr->width, fr->height);
  static const struct wp_presentation_feedback_listener verdict = {
      output, presented, discarded};
  struct wp_presentation_feedback *feedback =
      wp_presentation_feedback(clock_source, host.surface);
  wp_presentation_feedback_add_listener(feedback, &verdict, s);
  if (!pacer) {
    static const struct wl_callback_listener frame = {next_frame};
    pacer = wl_surface_frame(host.surface);
    wl_callback_add_listener(pacer, &frame, NULL);
  }
  native_present();
  // Read sampled scanlines from the exact shared frame we submitted.
  uint32_t *row = malloc(fr->width * 4);
  if (!row)
    abort();
  for (int y = 8; y < fr->height; y += 23) {
    if (pread(fr->fd, row, fr->width * 4, y * fr->width * 4) != fr->width * 4)
      abort();
    for (int x = 8; x < fr->width; x += 37)
      s->hash = s->hash * 1000003 + row[x];
  }
  free(row);
}
U vt_event(U ms) {
  (void)ms;
  static bool selected;
  for (;;) {
    U elapsed = SDL_GetTicks() - start;
    if (elapsed > 3700)
      return 1;
    U code = native_event(0);
    if (code == 1 || code == 2 || code == 6)
      return code;
    if (!selected) {
      selected = true;
      return '2';
    }
    if (elapsed >= 3500) {
      SDL_Delay(1);
      continue;
    }
    if (pacer) {
      struct pollfd fd = {wl_display_get_fd(host.display), POLLIN, 0};
      poll(&fd, 1, 2);
      continue;
    }
    events++;
    if (getenv("PRESENT_RESIZE")) {
      SDL_Delay(1);
      return 0;
    }
    return events % 32 < 16 ? 135 : 134;
  }
}
static int compare(const void *l, const void *r) {
  U a = *(const U *)l, b = *(const U *)r;
  return (a > b) - (a < b);
}
void vt_finish(void) {
  U prev = 0, hash = 0, gaps[8192] = {0};
  int changed = 0, visible = 0, ngaps = 0, total = 0;
  for (int i = 0; i < submitted; i++) {
    Sample s = samples[i];
    if (!s.timed)
      continue;
    total++;
    if (s.visible && s.visible > prev) {
      visible++;
      if (s.hash != hash) {
        changed++;
        hash = s.hash;
      }
      if (prev)
        gaps[ngaps++] = s.visible - prev;
      prev = s.visible;
    }
  }
  qsort(gaps, ngaps, sizeof *gaps, compare);
  fprintf(stderr,
          "presentation clock=%u first_ns=%lu flags=0x%x inputs=%d total=%d "
          "discarded=%d unresolved=%d\n",
          domain, first, flags, events, submitted, lost,
          submitted - received - lost);
  fprintf(stderr,
          "window=%.1fs submitted=%d presented=%d changed=%d changed_fps=%.2f "
          "median_ms=%.2f p95_ms=%.2f\n",
          3., total, visible, changed, changed / 3., gaps[ngaps / 2] / 1.e6,
          gaps[ngaps * 95 / 100] / 1.e6);
  const char *birth = getenv("HOST_MEASURE_START_NS");
  if (first && birth && domain == CLOCK_MONOTONIC) {
    U launch = strtoull(birth, NULL, 10);
    if (launch < first)
      fprintf(stderr, "instrumented launch to presentation %.3f ms\n",
              (first - launch) / 1000000.);
  }
  if (pacer)
    wl_callback_destroy(pacer);
  if (clock_source)
    wp_presentation_destroy(clock_source);
  native_finish();
  if (getenv("PRESENT_RESIZE")) {
    int sizes = 0, last = 0;
    for (int j = 0; j < submitted; j++) {
      if (!samples[j].visible || !samples[j].timed)
        continue;
      if (samples[j].width != last)
        sizes++;
      last = samples[j].width;
    }
    fprintf(stderr, "distinct successive presented widths=%d rate=%.2f/s\n",
            sizes, sizes / 3.);
    if (sizes < 360)
      exit(1);
  }
  if (!first || !total || changed < 2)
    exit(77);
  if (changed < 360 || submitted != received + lost)
    exit(1);
}
#ifdef HOST_ONLY
int main(void) {
  if (!vt_start())
    return 1;
  int offset = 0;
  U e = 0;
  while (e != 1) {
    if (e == 135)
      offset++;
    if (e == 134)
      offset--;
    U width = vt_begin();
    if (width) {
      for (U row = 0; row < vt_height() / 26; row++) {
        char text[80];
        int n = snprintf(text, sizeof text,
                         "Row %d    |    sample window    |    memory %d MiB",
                         (int)row + offset, (int)row + offset + 320);
        if (row == 5)
          vt_box(8, 26 * row, width - 16, 26, 8);
        vt_text(16, row * 26 + 20, 14, 1, (uint8_t *)text, n);
      }
      vt_present();
    }
    e = vt_event(1);
  }
  vt_finish();
}
#endif
