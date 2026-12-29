// Exercise the release raster path without touching an active compositor.
#include "../host.c"
#include <assert.h>
#include <time.h>

static uint64_t nanos(void) {
  struct timespec t;
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
  return t.tv_sec * 1000000000ull + t.tv_nsec;
}
static void window(Frame *f, int w, int h) {
  f->fd = memfd_create("test-frame", MFD_CLOEXEC);
  assert(f->fd >= 0 && !ftruncate(f->fd, w * h * 4));
  f->width = w;
  f->height = h;
}
static void draw(Frame *f, int tick) {
  host.drawing = f;
  host.length = host.used = 0;
  uint64_t data[61];
  for (int i = 0; i < 61; i++)
    data[i] = (tick + i) % 11 == 0 ? UINT64_MAX : (U)(tick * 3 + i * 5) % 100;
  for (int i = 0; i < 4; i++) {
    vt_box(18 + i * 300, 22, 290, 2, 2 + i);
    vt_plot(18 + i * 300, 45, 290, 88, 2 + i, data, 61, 0);
  }
  if (tick % 4 < 2)
    vt_icon(15, 105, 16, 7, (const uint8_t *)"missing", 7);
  for (int i = 0; i < 36; i++) {
    char text[64];
    int n = i < 10 ? (i + tick / 2) % 10 : i;
    int y = i * 32 + 170;
    if (n == 3)
      vt_box(12, y - 20, 1160, 29, 18);
    if (n % 3 == 1)
      vt_icon(25, y - 13, 16, 7, (uint8_t *)"missing", 7);
    for (int j = 0; j < 6; j++) {
      int len = snprintf(text, sizeof text, "w. %d %s", n * 7 + j,
                         n % 2 ? "ü" : "world");
      vt_text(45 + 200 * j, y, 13 + j % 2, j + 1, (uint8_t *)text, len);
    }
  }
  int x = 52 + tick * 3;
  vt_box(x, 1350, 34, 4, 7);
  vt_text(x, 1380, 17, 3, (const uint8_t *)"µ°C", 5);
  assert(!host.failed);
}
static void verify(Frame *a, Frame *b) {
  uint8_t buf[32768], other[sizeof buf];
  for (int i = 0, n = a->width * a->height * 4; i < n;) {
    int m = n - i > (int)sizeof buf ? (int)sizeof buf : n - i;
    assert(pread(a->fd, buf, m, i) == m);
    assert(pread(b->fd, other, m, i) == m);
    if (memcmp(buf, other, m)) {
      for (int j = 0; j < m; j++)
        if (buf[j] != other[j]) {
          fprintf(stderr, "pixel mismatch at %d,%d\n", (i + j) / 4 % a->width,
                  (i + j) / 4 / a->width);
          abort();
        }
    }
    i += m;
  }
}
int main(int argc, char **argv) {
  (void)argv;
  memcpy(host.colours, fallback, sizeof fallback);
  Frame frames[3] = {0};
  for (int i = 0; i < 3; i++)
    window(&frames[i], 1261, 1390);
  if (argc == 1) {
    host.sx = host.sy = 3.7;
    U values[] = {50, UINT64_MAX};
    for (int i = 0; i < 2; i++) {
      host.drawing = frames;
      host.used = host.length = 0;
      vt_plot(14, 79, 180, 52, 2, values, 2, 0);
      assert(rasterize(frames));
      values[0] = UINT64_MAX;
    }
    assert(rasterize(frames + 1));
    verify(frames, frames + 1);

    // A broad box update expands the copy to the entire scanline. Keep
    // static ink outside that box even when it shares no damaged pixels.
    host.sx = host.sy = 1;
    for (int i = 0; i < 2; i++) {
      host.drawing = frames;
      host.used = host.length = 0;
      vt_box(10, 50, 920, 40, i + 2);
      vt_text(1100, 75, 14, 1, (const uint8_t *)"Unchanged", 9);
      assert(rasterize(frames));
    }
    assert(rasterize(frames + 1));
    verify(frames, frames + 1);

    for (int i = 0; i < 2; i++) {
      window(&host.frames[i], 1261, 1390);
      size_t mbytes = 250 * 1261 * 4;
      void *p = mmap(NULL, mbytes, PROT_READ | PROT_WRITE, MAP_SHARED,
                     host.frames[i].fd, 0);
      assert(p != MAP_FAILED);
      host.frames[i].pixels = p;
      host.frames[i].map_size = mbytes;
      host.frames[i].map_rows = 250;
    }
    for (int tick = 0; tick < 8; tick++) {
      Frame *f = &host.frames[tick % 2];
      draw(f, tick < 4 ? tick : 3);
      if (tick >= 4)
        vt_box(20 + tick * 7, 45, 1, 88, 1);
      assert(rasterize(f));
      free(frames[2].ops);
      frames[2].ops = NULL;
      assert(rasterize(&frames[2]));
      verify(f, &frames[2]);
    }
    host.sx = host.sy = 1.25;
    clear_all_fonts();
    for (int tick = 0; tick < 6; tick++) {
      Frame *f = &host.frames[tick % 2];
      if (tick == 2)
        reclaim_memory(RSS_RECLAIM_KIB);
      draw(f, tick);
      assert(rasterize(f));
      free(frames[2].ops);
      frames[2].ops = NULL;
      assert(rasterize(&frames[2]));
      verify(f, &frames[2]);
    }
    host.band_bytes = BAND_BYTES;
    free(host.tile);
    host.tile = NULL;
    for (int i = 0; i < 2; i++) {
      unmap_frame(&host.frames[i]);
      free(host.frames[i].ops);
      free(host.frames[i].data);
      close(host.frames[i].fd);
      host.frames[i] = (Frame){0};
    }
  }
  int count = argc > 1 ? 180 : 48;
  uint64_t ns = 0;
  for (int tick = 0; tick < count; tick++) {
    if (tick == 0 || (argc == 1 && tick % 12 == 0)) {
      host.sx = host.sy = 1 + tick / 48.;
      for (int j = 0; j < 64; j++)
        if (host.fonts[j]) {
          cairo_scaled_font_destroy(host.fonts[j]);
          host.fonts[j] = NULL;
        }
    }
    if (argc == 1 && tick % 7 == 0)
      host.colours[1] ^= 0xffafff;
    Frame *f = frames + (tick % 2);
    draw(f, tick);
    uint64_t start = nanos();
    assert(rasterize(f));
    ns += nanos() - start;
    if (argc == 1 || tick % 20 == 0) {
      free(frames[2].ops);
      frames[2].ops = NULL;
      assert(rasterize(&frames[2]));
      verify(f, &frames[2]);
    }
  }
  for (int i = 0; i < 3; i++) {
    free(frames[i].ops);
    free(frames[i].data);
    close(frames[i].fd);
  }
  vt_finish();
  printf("frames=%d errors=0 mean_us=%.2f\n", count,
         (double)ns / count / 1000.);
}
