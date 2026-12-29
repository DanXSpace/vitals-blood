#define _GNU_SOURCE
#include "host.h"
#include <SDL3/SDL.h>
#include <cairo/cairo.h>
#include <errno.h>
#include <fontconfig/fontconfig.h>
#include <limits.h>
#include <malloc.h>
#include <math.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <wayland-client.h>

__attribute__((weak)) int vt_ready_fd(void);
__attribute__((weak)) void vt_ready_ack(void);

typedef uint64_t U;

typedef struct {
  struct wl_buffer *buffer;
  int fd;
  int width, height;
  bool owned_by_compositor;
  uint8_t *pixels;
  size_t map_size;
  int map_rows;
  void *ops;
  uint8_t *data;
  size_t length, ops_cap, data_cap;
  unsigned colours[10];
  double sx, sy;
} Frame;

static const unsigned fallback[] = {0x1a1b26, 0xc0caf5, 0x7aa2f7, 0xbb9af7,
                                    0x9ece6a, 0xff9e64, 0x7dcfff, 0x7aa2f7,
                                    0x414868, 0xf7768e};
static const char *keys[] = {"background", "foreground", "blue", "magenta",
                             "green",      "orange",     "cyan", "accent",
                             "muted",      "red"};

typedef struct {
  int x1, x2;
} Span;
typedef struct {
  enum { LABEL, BOX, PLOT, ICON } type;
  int top, bottom, left, right;
  U x, y, w, h, c, count, next;
  size_t offset, bytes;
} Op;
enum {
  ICON_COUNT = 24,
  BAND_BYTES = 768 * 1024,
  BAND_MIN_BYTES = 256 * 1024,
  MAP_BUDGET = 1536 * 1024,
  RSS_CAP_KIB = 19968,
  RSS_RECLAIM_KIB = 22528
};
typedef struct {
  char name[96];
  cairo_surface_t *image;
} Icon;
typedef struct {
  double sx, sy;
  cairo_scaled_font_t *fonts[64];
} FontSet;
enum { FONT_SETS = 4 };
static struct {
  Icon icons[ICON_COUNT];
  unsigned next_icon;
  uint8_t *tile;
  size_t band_bytes;
  Span *spans, *other_spans;
  int spans_cap;
  Op *commands;
  uint8_t *data;
  size_t used, length, capacity, bytes;
  bool failed;
  double sx, sy;
  SDL_Window *window;
  struct wl_display *display;
  struct wl_shm *shm;
  struct wl_surface *surface;
  Frame frames[2], *drawing;
  cairo_t *ctx;
  cairo_scaled_font_t *fonts[64];
  FontSet font_sets[FONT_SETS];
  unsigned next_font_set;
  unsigned colours[10];
  char theme[PATH_MAX], config[PATH_MAX], family[256];
  struct timespec font_time;
  ino_t font_inode;
  struct timespec mtime;
  ino_t inode;
  U theme_check, previous_commit, rss_check;
  int held_keys;
  bool retry, typing, guard;
  struct wl_callback *ack;
  unsigned zoom, preferred_zoom;
  char input[512];
  U height;
} host;

static void clear_fonts(cairo_scaled_font_t *fonts[64]) {
  for (int i = 0; i < 64; i++) {
    if (fonts[i])
      cairo_scaled_font_destroy(fonts[i]);
    fonts[i] = NULL;
  }
}
static void clear_inactive_fonts(void) {
  for (int s = 0; s < FONT_SETS; s++) {
    clear_fonts(host.font_sets[s].fonts);
    host.font_sets[s].sx = host.font_sets[s].sy = 0;
  }
  host.next_font_set = 0;
}
static void clear_all_fonts(void) {
  clear_fonts(host.fonts);
  clear_inactive_fonts();
}
static void switch_font_scale(double sx, double sy) {
  if (host.sx > 0 && host.sy > 0) {
    int dst = -1;
    for (int s = 0; s < FONT_SETS; s++) {
      if (host.font_sets[s].sx == host.sx && host.font_sets[s].sy == host.sy) {
        dst = s;
        break;
      }
      if (dst < 0 && host.font_sets[s].sx == 0)
        dst = s;
    }
    if (dst < 0)
      dst = (int)(host.next_font_set++ % FONT_SETS);
    clear_fonts(host.font_sets[dst].fonts);
    host.font_sets[dst].sx = host.sx;
    host.font_sets[dst].sy = host.sy;
    memcpy(host.font_sets[dst].fonts, host.fonts, sizeof host.fonts);
    memset(host.fonts, 0, sizeof host.fonts);
  } else {
    clear_fonts(host.fonts);
  }
  for (int s = 0; s < FONT_SETS; s++) {
    if (host.font_sets[s].sx == sx && host.font_sets[s].sy == sy) {
      memcpy(host.fonts, host.font_sets[s].fonts, sizeof host.fonts);
      memset(host.font_sets[s].fonts, 0, sizeof host.fonts);
      host.font_sets[s].sx = host.font_sets[s].sy = 0;
      return;
    }
  }
}
static bool reload_font(void) {
  struct stat st = {0};
  if (stat(host.config, &st))
    memset(&st, 0, sizeof st);
  if (host.font_inode == st.st_ino &&
      host.font_time.tv_sec == st.st_mtim.tv_sec &&
      host.font_time.tv_nsec == st.st_mtim.tv_nsec)
    return false;
  if (host.font_inode && !FcInitReinitialize())
    return false;
  host.font_inode = st.st_ino;
  host.font_time = st.st_mtim;
  FcPattern *p = FcNameParse((const FcChar8 *)"monospace");
  if (!p)
    return false;
  FcConfigSubstitute(NULL, p, FcMatchPattern);
  FcDefaultSubstitute(p);
  FcResult res;
  FcPattern *match = FcFontMatch(NULL, p, &res);
  FcPatternDestroy(p);
  if (!match)
    return false;
  FcChar8 *name;
  if (FcPatternGetString(match, FC_FAMILY, 0, &name) == FcResultMatch)
    snprintf(host.family, sizeof host.family, "%s", name);
  FcPatternDestroy(match);
  clear_all_fonts();
  for (int i = 0; i < 2; i++) {
    host.frames[i].length = 0;
    host.frames[i].sx = 0;
  }
  host.sx = 0;
  return true;
}

static double linear(unsigned byte) {
  double v = (byte & 255) / 255.;
  return v <= .04045 ? v / 12.92 : pow((v + .055) / 1.055, 2.4);
}
static double luminance(unsigned rgb) {
  return .2126 * linear(rgb >> 16) + .7152 * linear(rgb >> 8) +
         .0722 * linear(rgb);
}
// A partial theme may pair a light background with dark-theme defaults.
static void contrast(unsigned *c) {
  double bg = luminance(c[0]);
  unsigned target = bg > .179 ? 0 : 255;
  for (int i = 1; i < 10; i++) {
    unsigned orig = c[i];
    for (unsigned k = 1; k <= 32; k++) {
      double v = luminance(c[i]);
      if ((v + .05) >= (bg + .05) * 6 || (bg + .05) >= (v + .05) * 6)
        break;
      c[i] = 0;
      for (int shift = 0; shift <= 16; shift += 8)
        c[i] |= ((((orig >> shift) & 255) * (32 - k) + target * k) / 32)
                << shift;
    }
  }
}
static bool reload_palette(void) {
  struct stat info;
  unsigned colours[10];
  memcpy(colours, fallback, sizeof colours);
  host.theme_check = SDL_GetTicks() + 500;
  if (stat(host.theme, &info) == 0) {
    if (host.inode == info.st_ino && host.mtime.tv_sec == info.st_mtim.tv_sec &&
        host.mtime.tv_nsec == info.st_mtim.tv_nsec)
      return false;
    FILE *f = fopen(host.theme, "r");
    if (!f)
      return false;
    char line[512], key[32], value[7];
    while (fgets(line, sizeof line, f)) {
      int consumed = 0;
      if (sscanf(line, " %31[a-z_] = \"#%6[0-9A-Fa-f]\"%n", key, value,
                 &consumed) != 2 ||
          !consumed || strlen(value) != 6)
        continue;
      for (size_t i = 0; i < 10; i++)
        if (!strcmp(key, keys[i]))
          colours[i] = strtoul(value, NULL, 16);
    }
    fclose(f);
    host.inode = info.st_ino;
    host.mtime = info.st_mtim;
  } else
    host.inode = 0;
  contrast(colours);
  if (!memcmp(host.colours, colours, sizeof colours))
    return false;
  memcpy(host.colours, colours, sizeof colours);
  return true;
}

static void global(void *opaque, struct wl_registry *registry, uint32_t name,
                   const char *iface, uint32_t version) {
  (void)opaque;
  if (!host.shm && version >= 1 && !strcmp(iface, "wl_shm"))
    host.shm = wl_registry_bind(registry, name, &wl_shm_interface, 1);
}

static void removed(void *opaque, struct wl_registry *registry, uint32_t name) {
  (void)opaque;
  (void)registry;
  (void)name;
}
static const struct wl_registry_listener globals = {global, removed};

static void unmap_frame(Frame *f) {
  if (!f->pixels)
    return;
  munmap(f->pixels, f->map_size);
  f->pixels = NULL;
  f->map_size = 0;
  f->map_rows = 0;
}
static size_t current_rss_kib(void) {
  FILE *fp = fopen("/proc/self/statm", "r");
  if (!fp)
    return RSS_CAP_KIB;
  unsigned long total = 0, rss = 0;
  int ok = fscanf(fp, "%lu %lu", &total, &rss) == 2;
  fclose(fp);
  if (!ok)
    return RSS_CAP_KIB;
  long page = sysconf(_SC_PAGESIZE);
  return page > 0 ? (size_t)rss * (size_t)(page / 1024) : RSS_CAP_KIB;
}
static void reclaim_memory(size_t rss) {
  if (rss >= RSS_CAP_KIB)
    clear_inactive_fonts();
  if (rss >= RSS_RECLAIM_KIB) {
    unmap_frame(&host.frames[0]);
    unmap_frame(&host.frames[1]);
    if (host.band_bytes > BAND_MIN_BYTES) {
      free(host.tile);
      host.tile = NULL;
      host.band_bytes = BAND_MIN_BYTES;
      for (int i = 0; i < 2; i++) {
        host.frames[i].length = 0;
        host.frames[i].sx = 0;
      }
    }
    malloc_trim(0);
  }
}
static void try_map_frame(Frame *f, size_t rss) {
  if (!f || f->pixels || f->fd < 0 || f->width <= 0 || f->height <= 0)
    return;
  Frame *sib = f == &host.frames[0]   ? &host.frames[1]
               : f == &host.frames[1] ? &host.frames[0]
                                      : NULL;
  if (rss >= RSS_CAP_KIB) {
    reclaim_memory(rss);
    if (sib)
      unmap_frame(sib);
    return;
  }
  size_t avail = (RSS_CAP_KIB - rss) * 1024;
  size_t per_buf = MAP_BUDGET / 2;
  if (!sib || !sib->pixels)
    avail /= 2;
  if (avail < per_buf)
    per_buf = avail;
  int stride = f->width * 4;
  int mrows = (int)(per_buf / (size_t)stride);
  if (mrows > f->height)
    mrows = f->height;
  if (mrows > 0) {
    size_t mbytes = (size_t)mrows * (size_t)stride;
    void *p = mmap(NULL, mbytes, PROT_READ | PROT_WRITE, MAP_SHARED, f->fd, 0);
    if (p != MAP_FAILED) {
      f->pixels = p;
      f->map_size = mbytes;
      f->map_rows = mrows;
    }
  }
}
static void discard(Frame *f) {
  if (!f->buffer)
    return;
  unmap_frame(f);
  wl_buffer_destroy(f->buffer);
  close(f->fd);
  free(f->ops);
  free(f->data);
  *f = (Frame){0};
}
static void released(void *data, struct wl_buffer *buffer) {
  (void)buffer;
  Frame *frame = data;
  frame->owned_by_compositor = false;
}
static const struct wl_buffer_listener releases = {released};

static bool allocate(Frame *f, int width, int height) {
  if (f->width == width && f->height == height)
    return true;
  discard(f);
  if (width <= 0 || height <= 0 || width > INT_MAX / 4 / height)
    return false;
  int size = 4 * width * height;
  int fd = memfd_create("vitals-frame", MFD_CLOEXEC);
  if (fd < 0)
    return false;
  if (ftruncate(fd, size) < 0) {
    close(fd);
    return false;
  }
  struct wl_shm_pool *pool = wl_shm_create_pool(host.shm, fd, size);
  if (!pool) {
    close(fd);
    return false;
  }
  struct wl_buffer *buffer = wl_shm_pool_create_buffer(
      pool, 0, width, height, width * 4, WL_SHM_FORMAT_XRGB8888);
  wl_shm_pool_destroy(pool);
  if (!buffer) {
    close(fd);
    return false;
  }
  *f = (Frame){.buffer = buffer, .fd = fd, .width = width, .height = height};
  if (wl_buffer_add_listener(buffer, &releases, f) < 0) {
    discard(f);
    return false;
  }
  try_map_frame(f, current_rss_kib());
  return true;
}

void vt_finish(void) {
  if (host.ack)
    wl_callback_destroy(host.ack);
  clear_all_fonts();
  for (int i = 0; i < ICON_COUNT; i++)
    if (host.icons[i].image)
      cairo_surface_destroy(host.icons[i].image);
  free(host.tile);
  free(host.spans);
  free(host.other_spans);
  free(host.commands);
  free(host.data);
  for (unsigned i = 0; i < 2; i++)
    discard(&host.frames[i]);
  if (host.shm)
    wl_shm_destroy(host.shm);
  if (host.window)
    SDL_DestroyWindow(host.window);
  SDL_QuitSubSystem(SDL_INIT_VIDEO);
  memset(&host, 0, sizeof host);
}

U vt_start(void) {
  if (host.window)
    return 1;
  SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "wayland", SDL_HINT_OVERRIDE);
  SDL_SetHint(SDL_HINT_VIDEO_WAYLAND_ALLOW_LIBDECOR, "0");
  SDL_SetHint(SDL_HINT_APP_ID, "vitals-blood");
  if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
    goto error;
  host.window =
      SDL_CreateWindow("Vitals for Omarchy", 1040, 720,
                       SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
  if (!host.window)
    goto error;
  SDL_SetWindowMinimumSize(host.window, 360, 360);
  SDL_PropertiesID props = SDL_GetWindowProperties(host.window);
  host.display = SDL_GetPointerProperty(
      props, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, NULL);
  if (!host.display)
    goto error;
  struct wl_registry *r = wl_display_get_registry(host.display);
  if (!r)
    goto error;
  bool ready = wl_registry_add_listener(r, &globals, NULL) == 0 &&
               wl_display_roundtrip(host.display) >= 0 && host.shm;
  wl_registry_destroy(r);
  if (!ready)
    goto error;
  host.zoom = host.preferred_zoom = 100;
  const char *base = getenv("XDG_STATE_HOME"), *home = getenv("HOME");
  if (base && *base)
    snprintf(host.theme, sizeof host.theme,
             "%s/omarchy/current/theme/colors.toml", base);
  else if (home)
    snprintf(host.theme, sizeof host.theme,
             "%s/.local/state/omarchy/current/theme/colors.toml", home);
  const char *config = getenv("XDG_CONFIG_HOME");
  if (config && *config)
    snprintf(host.config, sizeof host.config, "%s/fontconfig/fonts.conf",
             config);
  else if (home)
    snprintf(host.config, sizeof host.config,
             "%s/.config/fontconfig/fonts.conf", home);
  reload_font();
  reload_palette();
  malloc_trim(0);
  return 1;
error:
  fprintf(stderr, "Vitals could not open a Wayland shared-memory window. %s\n",
          SDL_GetError());
  vt_finish();
  return 0;
}

void vt_zoom(U percent) {
  host.zoom = host.preferred_zoom = percent < 75    ? 75
                                    : percent > 200 ? 200
                                                    : (unsigned)percent;
}

static void ink(U colour, double alpha) {
  unsigned rgb = host.colours[colour % 10];
  cairo_set_source_rgba(host.ctx, (rgb >> 16) / 255., ((rgb >> 8) & 255) / 255.,
                        (rgb & 255) / 255.,
                        alpha * (colour == 18   ? .09
                                 : colour == 8  ? .25
                                 : colour == 11 ? .86
                                                : 1.));
}
U vt_begin(void) {
  if (!host.window || host.drawing)
    return 0;
  int width, height, pw, ph;
  SDL_PropertiesID props = SDL_GetWindowProperties(host.window);
  host.surface = SDL_GetPointerProperty(
      props, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, NULL);
  if (!host.surface || !SDL_GetWindowSize(host.window, &width, &height) ||
      !SDL_GetWindowSizeInPixels(host.window, &pw, &ph) || width <= 0 ||
      height <= 0)
    return 0;
  // Keep the 320 × 350 logical layout usable when a tile is smaller than
  // the requested text scale allows. Restore the preference on enlargement.
  host.zoom = host.preferred_zoom;
  if (width * 100u / 320 < host.zoom)
    host.zoom = width * 100u / 320;
  if (height * 100u / 350 < host.zoom)
    host.zoom = height * 100u / 350;
  if (!host.zoom)
    return 0;
  Frame *frame =
      host.frames[0].owned_by_compositor ? &host.frames[1] : &host.frames[0];
  if (frame->owned_by_compositor) {
    host.retry = true;
    return 0;
  }
  if (!allocate(frame, pw, ph))
    return 0;
  host.drawing = frame;
  host.retry = false;
  host.failed = false;
  host.used = host.length = 0;
  double sx = (double)pw / width * host.zoom / 100.,
         sy = (double)ph / height * host.zoom / 100.;
  float ds = SDL_GetWindowDisplayScale(host.window);
  if (ds > 0.f && fabs(pw - width * (double)ds) <= 2.0 &&
      fabs(ph - height * (double)ds) <= 2.0) {
    sx = sy = (double)ds * host.zoom / 100.;
  }
  if (host.sx != sx || host.sy != sy) {
    switch_font_scale(sx, sy);
    size_t rss = current_rss_kib();
    if (rss >= RSS_CAP_KIB) {
      unmap_frame(&host.frames[0]);
      unmap_frame(&host.frames[1]);
      reclaim_memory(rss);
    }
    malloc_trim(0);
  } else {
    U now = SDL_GetTicks();
    if (now >= host.rss_check) {
      host.rss_check = now + 2000;
      size_t rss = current_rss_kib();
      if (rss >= RSS_CAP_KIB)
        reclaim_memory(rss);
      else if (!frame->pixels && rss + 1024 < RSS_CAP_KIB)
        try_map_frame(frame, rss);
    }
  }
  host.sx = sx;
  host.sy = sy;
  host.height = (U)height * 100 / host.zoom;
  return (U)width * 100 / host.zoom;
}
U vt_height(void) { return host.height; }
static void paint_plot(U x, U y, U w, U h, U c, const U *values, size_t count,
                       U next);

static void queue(Op op, const void *raw, size_t bytes) {
  if (!host.drawing || host.failed)
    return;
  if (host.length >= host.capacity) {
    size_t cap = host.capacity ? host.capacity * 2 : 512;
    Op *larger = reallocarray(host.commands, cap, sizeof(Op));
    if (!larger) {
      host.failed = true;
      return;
    }
    host.commands = larger;
    host.capacity = cap;
  }
  op.bytes = bytes;
  if (bytes) {
    if (host.used + bytes > host.bytes) {
      size_t cap = (host.used + bytes) * 2;
      if (cap < 16384)
        cap = 16384;
      uint8_t *larger = realloc(host.data, cap);
      if (!larger) {
        host.failed = true;
        return;
      }
      host.data = larger;
      host.bytes = cap;
    }
    op.offset = host.used;
    memcpy(host.data + op.offset, raw, bytes);
    host.used += (bytes + 7) & ~(size_t)7;
  }
  int top = op.y * host.sy;
  int bottom = (op.y + op.h) * host.sy;
  if (op.type == LABEL) {
    top -= 2 * op.h * host.sy;
  }
  op.left = -1;
  int margin = op.type == PLOT ? (int)ceil(host.sy) + 2 : 3;
  op.top = top - margin;
  op.bottom = bottom + margin;
  host.commands[host.length++] = op;
}
void vt_box(U x, U y, U w, U h, U c) {
  if (w && h)
    queue((Op){.type = BOX, .x = x, .y = y, .w = w, .h = h, .c = c}, NULL, 0);
}
void vt_text(U x, U y, U size, U c, const uint8_t *text, size_t len) {
  if (!text || !len || !size)
    return;
  char clean[2048], *p = clean;
  const char *s = (const char *)text;
  while (len && p <= clean + sizeof clean - 5) {
    Uint32 cp = SDL_StepUTF8(&s, &len);
    if (!cp)
      break;
    p = SDL_UCS4ToUTF8(cp < 32 ? ' ' : cp, p);
  }
  *p = 0;
  queue((Op){.type = LABEL, .x = x, .y = y, .h = size, .c = c}, clean,
        p - clean + 1);
}
void vt_plot(U x, U y, U w, U h, U c, const U *values, size_t count, U next) {
  if (!values || !count || !w || !h || count > 65536)
    return;
  queue((Op){.type = PLOT,
             .x = x,
             .y = y,
             .w = w,
             .h = h,
             .c = c,
             .count = count,
             .next = next},
        values, count * sizeof(U));
}
void vt_icon(U x, U y, U size, U colour, const uint8_t *name, size_t len) {
  char key[96] = {0};
  if (name && len && len < sizeof key) {
    memcpy(key, name, len);
    if (strspn(key, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz012345"
                    "6789_-+.") != len ||
        key[0] == '.')
      key[0] = 0;
  }
  if (size)
    queue((Op){.type = ICON, .x = x, .y = y, .w = size, .h = size, .c = colour},
          key, strlen(key) + 1);
}
static cairo_surface_t *find_icon(const char *key) {
  if (!*key)
    return NULL;
  for (size_t i = 0; i < ICON_COUNT; i++)
    if (strcmp(key, host.icons[i].name) == 0)
      return host.icons[i].image;
  Icon *slot = &host.icons[host.next_icon++ % ICON_COUNT];
  if (slot->image)
    cairo_surface_destroy(slot->image);
  snprintf(slot->name, sizeof slot->name, "%s", key);
  slot->image = NULL;
  const char *dirs[] = {"/usr/share/icons/hicolor/32x32/apps",
                        "/usr/share/icons/hicolor/48x48/apps",
                        "/usr/share/icons/hicolor/64x64/apps",
                        "/usr/share/pixmaps"};
  for (size_t i = 0; i < 4; i++) {
    char path[256];
    snprintf(path, sizeof path, "%s/%s.png", dirs[i], key);
    if (access(path, R_OK))
      continue;
    cairo_surface_t *image = cairo_image_surface_create_from_png(path);
    if (cairo_surface_status(image) == CAIRO_STATUS_SUCCESS &&
        cairo_image_surface_get_width(image) > 0 &&
        cairo_image_surface_get_width(image) <= 128 &&
        cairo_image_surface_get_height(image) > 0 &&
        cairo_image_surface_get_height(image) <= 128) {
      slot->image = image;
      break;
    }
    cairo_surface_destroy(image);
  }
  return slot->image;
}
static void paint_icon(Op op) {
  cairo_t *cr = host.ctx;
  cairo_surface_t *image = find_icon((char *)host.data + op.offset);
  if (!image) {
    ink(op.c, 1);
    cairo_rectangle(cr, op.x + op.w / 5, op.y + op.h / 5, (op.w * 3 + 4) / 5,
                    (op.h * 3 + 4) / 5);
    cairo_fill(cr);
    return;
  }
  cairo_save(cr);
  cairo_translate(cr, op.x, op.y);
  cairo_scale(cr, (double)op.w / cairo_image_surface_get_width(image),
              (double)op.h / cairo_image_surface_get_height(image));
  cairo_set_source_surface(cr, image, 0, 0);
  cairo_paint(cr);
  cairo_restore(cr);
}

// Delay ink measurement until a buffer is reused. Resizes and first paint
// need every operation. Only incremental frames need horizontal bounds.
static void bounds(const Frame *frame, Op *op, const uint8_t *data) {
  int x1 = op->x * host.sx - 4, x2 = (op->x + op->w) * host.sx + 5;
  int y1 = op->top, y2 = op->bottom;
  if (op->type == PLOT) {
    // A single sample extends 1.5 logical pixels to the left.
    x1 -= (int)ceil(1.5 * host.sx);
    x2 += (int)ceil(host.sx);
  }
  if (op->type == LABEL) {
    if (op->h < 64 && host.fonts[op->h]) {
      cairo_text_extents_t e;
      cairo_scaled_font_text_extents(host.fonts[op->h],
                                     (const char *)data + op->offset, &e);
      x1 = (op->x + e.x_bearing) * host.sx - 3;
      x2 = (op->x + e.x_bearing + e.width) * host.sx + 4;
      y1 = (op->y + e.y_bearing) * host.sy - 3;
      y2 = (op->y + e.y_bearing + e.height) * host.sy + 4;
    } else {
      x1 = 0;
      x2 = frame->width;
    }
  }
  op->left = x1 < 0 ? 0 : x1;
  op->right = x2 > frame->width ? frame->width : x2;
  if (y1 > op->top)
    op->top = y1;
  if (y2 < op->bottom)
    op->bottom = y2;
}
static bool visible(const Span *spans, const Op *op, int y, int rows) {
  int start = op->top < y ? y : op->top,
      end = op->bottom > y + rows ? y + rows : op->bottom;
  for (int k = start; k < end; k++) {
    if (spans[k].x2 > op->left && spans[k].x1 < op->right)
      return true;
  }
  return false;
}
static void paint(int y, int clip_y, int clip_rows, const Span *spans) {
  cairo_t *cr = host.ctx;
  if (!spans) {
    ink(0, 1);
    cairo_paint(cr);
  }
  cairo_translate(cr, 0, -y);
  cairo_scale(cr, host.sx, host.sy);
  U previous = 0;
  bool face_set = false;
  for (size_t i = 0; i < host.length; i++) {
    const Op *op = &host.commands[i];
    if (op->top >= clip_y + clip_rows || op->bottom <= clip_y)
      continue;
    if (spans && !visible(spans, op, clip_y, clip_rows))
      continue;
    switch (op->type) {
    case ICON:
      paint_icon(*op);
      break;
    case BOX:
      ink(op->c, 1);
      cairo_rectangle(cr, op->x, op->y, op->w, op->h);
      cairo_fill(cr);
      break;
    case LABEL:
      ink(op->c, 1);
      if (previous != op->h) {
        if (op->h < 64 && host.fonts[op->h]) {
          cairo_set_scaled_font(cr, host.fonts[op->h]);
        } else {
          if (!face_set) {
            cairo_select_font_face(cr, *host.family ? host.family : "monospace",
                                   CAIRO_FONT_SLANT_NORMAL,
                                   CAIRO_FONT_WEIGHT_NORMAL);
            face_set = true;
          }
          cairo_set_font_size(cr, op->h);
          if (op->h < 64)
            host.fonts[op->h] =
                cairo_scaled_font_reference(cairo_get_scaled_font(cr));
        }
        previous = op->h;
      }
      cairo_move_to(cr, op->x, op->y);
      cairo_show_text(cr, (char *)host.data + op->offset);
      break;
    case PLOT:
      paint_plot(op->x, op->y, op->w, op->h, op->c,
                 (const U *)(host.data + op->offset), op->count, op->next);
      break;
    }
  }
}
// Paint one bounded band at a time. The compositor still owns a complete
// shared frame. Its backing store is an anonymous memfd, never a disk file.
// Compare against the contents of this particular buffer, which can be
// older than the last presented frame. Any change invalidates both extents.
static void dirty(Span *spans, Frame *frame, const Op *op) {
  int x1 = op->left, x2 = op->right;
  int y1 = op->top < 0 ? 0 : op->top,
      y2 = op->bottom > frame->height ? frame->height : op->bottom;
  if (x1 >= x2)
    return;
  for (int k = y1; k < y2; k++) {
    if (!spans[k].x2 || spans[k].x1 > x1)
      spans[k].x1 = x1;
    if (spans[k].x2 < x2)
      spans[k].x2 = x2;
  }
}
// Align by location so one new icon or a longer label does not invalidate
// every subsequent row. Unmatched operations always dirty their own extent.
static void changes(Span *spans, Frame *frame, bool populate) {
  size_t i = 0, j = 0;
  Op *old = frame->ops;
  for (size_t k = 0; k < frame->length; k++)
    if (old[k].left < 0)
      bounds(frame, old + k, frame->data);
  while (i < frame->length || j < host.length) {
    const Op *a = i < frame->length ? old + i : NULL;
    Op *b = j < host.length ? host.commands + j : NULL;
    if (a && b && a->type == b->type && a->x == b->x && a->y == b->y) {
      if (a->w != b->w || a->h != b->h || a->c != b->c ||
          a->count != b->count || a->next != b->next || a->bytes != b->bytes ||
          (a->bytes &&
           memcmp(frame->data + a->offset, host.data + b->offset, a->bytes))) {
        if (b->left < 0)
          bounds(frame, b, host.data);
        dirty(spans, frame, a);
        dirty(spans, frame, b);
      } else if (populate && b->left < 0) {
        b->left = a->left;
        b->right = a->right;
        b->top = a->top;
        b->bottom = a->bottom;
      }
      i++;
      j++;
    } else if (!b || (a && (a->y < b->y || (a->y == b->y && a->x < b->x)))) {
      dirty(spans, frame, a);
      i++;
    } else {
      if (b->left < 0)
        bounds(frame, b, host.data);
      dirty(spans, frame, b);
      j++;
    }
  }
}
static bool copy_rows(Frame *dst, const Frame *src, int start, int count,
                      int stride) {
  while (count > 0) {
    int end = start + count;
    bool dm = dst->pixels && start < dst->map_rows;
    bool sm = src->pixels && start < src->map_rows;
    if (dm && end > dst->map_rows)
      end = dst->map_rows;
    if (sm && end > src->map_rows)
      end = src->map_rows;
    int chunk = end - start;
    off_t offset = (off_t)start * stride;
    size_t len = (size_t)chunk * stride;
    if (dm && sm) {
      memcpy(dst->pixels + offset, src->pixels + offset, len);
    } else if (dm) {
      size_t done = 0;
      while (done < len) {
        ssize_t n = pread(src->fd, dst->pixels + offset + done, len - done,
                          offset + (off_t)done);
        if (n < 0 && errno == EINTR)
          continue;
        if (n <= 0)
          return false;
        done += (size_t)n;
      }
    } else if (sm) {
      size_t done = 0;
      while (done < len) {
        ssize_t n = pwrite(dst->fd, src->pixels + offset + done, len - done,
                           offset + (off_t)done);
        if (n < 0 && errno == EINTR)
          continue;
        if (n <= 0)
          return false;
        done += (size_t)n;
      }
    } else {
      off_t in = offset, out = offset;
      while (len) {
        ssize_t n = copy_file_range(src->fd, &in, dst->fd, &out, len, 0);
        if (n < 0 && errno == EINTR)
          continue;
        if (n <= 0)
          return false;
        len -= (size_t)n;
      }
    }
    start += chunk;
    count -= chunk;
  }
  return true;
}
static bool rasterize(Frame *frame) {
  int stride = frame->width * 4;
  int mapped_h = frame->pixels ? frame->map_rows : 0;
  if (mapped_h > frame->height)
    mapped_h = frame->height;
  size_t bbytes = host.band_bytes ? host.band_bytes : BAND_BYTES;
  int rows = (int)(bbytes / (size_t)stride);
  if (!rows)
    return false;
  if (!host.tile) {
    host.tile = malloc(bbytes);
    if (!host.tile)
      return false;
    host.band_bytes = bbytes;
  }
  bool all = !frame->ops || frame->sx != host.sx || frame->sy != host.sy ||
             memcmp(frame->colours, host.colours, sizeof host.colours);
  if (frame->height > host.spans_cap) {
    Span *a = reallocarray(host.spans, frame->height, sizeof *a);
    Span *b = reallocarray(host.other_spans, frame->height, sizeof *b);
    if (a)
      host.spans = a;
    if (b)
      host.other_spans = b;
    if (a && b)
      host.spans_cap = frame->height;
  }
  Span *spans = frame->height <= host.spans_cap ? host.spans : NULL;
  if (!spans)
    all = true;
  if (!all) {
    memset(spans, 0, (size_t)frame->height * sizeof *spans);
    changes(spans, frame, true);
    Frame *sib = frame == &host.frames[0]   ? &host.frames[1]
                 : frame == &host.frames[1] ? &host.frames[0]
                                            : NULL;
    if (sib && sib->ops && sib->fd >= 0 && sib->width == frame->width &&
        sib->height == frame->height && sib->sx == host.sx &&
        sib->sy == host.sy &&
        !memcmp(sib->colours, host.colours, sizeof host.colours)) {
      memset(host.other_spans, 0, (size_t)frame->height * sizeof *spans);
      changes(host.other_spans, sib, false);
      for (int y = 0; y < frame->height;) {
        if (!spans[y].x2) {
          y++;
          continue;
        }
        int start = y;
        bool clean_in_sib = true, broad = false;
        while (y < frame->height && spans[y].x2) {
          if (host.other_spans[y].x2)
            clean_in_sib = false;
          if (spans[y].x2 - spans[y].x1 > frame->width / 2)
            broad = true;
          y++;
        }
        bool both_mapped = frame->pixels && sib->pixels && y <= mapped_h &&
                           y <= sib->map_rows;
        if (clean_in_sib && (both_mapped || stride <= 12288 || broad) &&
            copy_rows(frame, sib, start, y - start, stride)) {
          for (int k = start; k < y; k++)
            spans[k] = (Span){0, 0};
        }
      }
    }
    // Broaden before culling. Every pixel included in a coalesced write
    // must be reconstructed even if only part of that row changed.
    for (int y = 0; y < frame->height; y++) {
      if (spans[y].x2 - spans[y].x1 > frame->width * 2 / 3)
        spans[y] = (Span){0, frame->width};
    }
  }
  frame->length = 0;
  for (int y = 0; y < frame->height; y += rows) {
    int n = frame->height - y;
    if (n > rows)
      n = rows;
    int first = y, last = y + n;
    if (!all) {
      while (first < last && !spans[first].x2)
        first++;
      while (first < last && !spans[last - 1].x2)
        last--;
      if (first == last)
        continue;
    }
    bool direct = all && frame->pixels && y + n <= mapped_h;
    uint8_t *dst = direct ? frame->pixels + (size_t)y * stride : host.tile;
    if (!all) {
      unsigned fill = host.colours[0] | 0xff000000;
      for (int k = first; k < last; k++) {
        uint32_t *line = (uint32_t *)(dst + (size_t)(k - y) * stride);
        for (int x = spans[k].x1; x < spans[k].x2; x++)
          line[x] = fill;
      }
    }
    cairo_surface_t *image = cairo_image_surface_create_for_data(
        dst, CAIRO_FORMAT_RGB24, frame->width, n, stride);
    host.ctx = cairo_create(image);
    paint(y, first, last - first, all ? NULL : spans);
    bool ok = cairo_status(host.ctx) == CAIRO_STATUS_SUCCESS;
    cairo_destroy(host.ctx);
    host.ctx = NULL;
    cairo_surface_destroy(image);
    if (!ok)
      goto failed;
    if (!direct) {
      // Coalesce broad changes into one write. A narrow label only needs the
      // changed part of each scanline copied from the fully rendered band.
      for (int k = first; k < last;) {
        int from = k;
        int left = all ? 0 : spans[k].x1,
            right = all ? frame->width : spans[k].x2;
        bool in_map = k < mapped_h;
        k++;
        if (right <= left)
          continue;
        if (right - left == frame->width) {
          while (k < last && (k < mapped_h) == in_map &&
                 (all || spans[k].x2 - spans[k].x1 == frame->width))
            k++;
        }
        int off = (from - y) * stride + left * 4;
        int len = (k - from - 1) * stride + (right - left) * 4;
        if (in_map) {
          memcpy(frame->pixels + (size_t)y * stride + off, host.tile + off,
                 (size_t)len);
        } else {
          for (int i = 0; i < len;) {
            ssize_t copied = pwrite(frame->fd, host.tile + off + i, len - i,
                                    (off_t)stride * y + off + i);
            if (copied < 0 && errno == EINTR)
              continue;
            if (copied <= 0)
              goto failed;
            i += copied;
          }
        }
      }
    }
  }
  if (!frame->ops || host.length > frame->ops_cap) {
    Op *p = reallocarray(frame->ops, host.length ? host.length : 1, sizeof(Op));
    if (!p) {
      free(frame->ops);
      frame->ops = NULL;
      frame->ops_cap = 0;
      return true;
    }
    frame->ops = p;
    frame->ops_cap = host.length ? host.length : 1;
  }
  if (!frame->data || host.used + 1 > frame->data_cap) {
    uint8_t *p = realloc(frame->data, host.used + 1);
    if (!p) {
      free(frame->ops);
      frame->ops = NULL;
      frame->ops_cap = 0;
      return true;
    }
    frame->data = p;
    frame->data_cap = host.used + 1;
  }
  frame->length = host.length;
  if (host.length)
    memcpy(frame->ops, host.commands, host.length * sizeof(Op));
  if (host.used)
    memcpy(frame->data, host.data, host.used);
  frame->sx = host.sx;
  frame->sy = host.sy;
  memcpy(frame->colours, host.colours, sizeof host.colours);
  return true;
failed:
  free(frame->ops);
  frame->ops = NULL;
  frame->ops_cap = 0;
  return false;
}
static void acknowledged(void *data, struct wl_callback *cb, uint32_t time) {
  (void)data;
  (void)time;
  wl_callback_destroy(cb);
  host.ack = NULL;
}
static const struct wl_callback_listener listener = {acknowledged};
void vt_guard(void) { host.guard = true; }
U vt_seen(void) { return !host.ack && !host.guard; }
void vt_present(void) {
  Frame *frame = host.drawing;
  host.drawing = NULL;
  if (!frame || host.failed || !rasterize(frame))
    return;
  if (host.ack) {
    wl_callback_destroy(host.ack);
    host.ack = NULL;
  }
  if (host.guard) {
    host.ack = wl_surface_frame(host.surface);
    if (!host.ack)
      return;
    wl_callback_add_listener(host.ack, &listener, NULL);
    host.guard = false;
  }
  frame->owned_by_compositor = true;
  wl_surface_attach(host.surface, frame->buffer, 0, 0);
  wl_surface_damage(host.surface, 0, 0, INT_MAX, INT_MAX);
  wl_surface_commit(host.surface);
  wl_display_flush(host.display);
  host.previous_commit = SDL_GetTicks();
}
static void paint_plot(U x, U y, U w, U h, U c, const U *values, size_t count,
                       U next) {
  if (!host.ctx || !count || !values || !w || !h)
    return;
  cairo_t *cr = host.ctx;
  ink(1, .1);
  for (int j = 1; j < 4; j++)
    cairo_rectangle(cr, x, y + h * j / 4, w, 1);
  cairo_fill(cr);
  cairo_set_line_width(cr, 1.7);
  cairo_set_line_join(cr, CAIRO_LINE_JOIN_BEVEL);
  cairo_set_antialias(cr, CAIRO_ANTIALIAS_FAST);
  double dx = count > 1 ? (double)w / (count - 1) : 0;
  size_t i = 0;
  while (i < count) {
    size_t start = i;
    while (i < count) {
      U val = values[(next + i) % count];
      if (val > 100)
        break;
      if (i > start && i + 1 < count &&
          val == values[(next + i - 1) % count] &&
          val == values[(next + i + 1) % count]) {
        i++;
        continue;
      }
      double ax = x + dx * i, ay = y + h * (1. - val / 100.);
      if (i == start)
        cairo_move_to(cr, ax, ay);
      else
        cairo_line_to(cr, ax, ay);
      i++;
    }
    if (i > start) {
      ink(c, 1);
      if (i == start + 1)
        cairo_rel_line_to(cr, -1.5, 0);
      cairo_stroke_preserve(cr);
      cairo_line_to(cr, x + dx * (i - 1), y + h);
      cairo_line_to(cr, x + dx * start, y + h);
      cairo_close_path(cr);
      cairo_set_antialias(cr, CAIRO_ANTIALIAS_NONE);
      ink(c, .19);
      cairo_fill(cr);
      cairo_set_antialias(cr, CAIRO_ANTIALIAS_FAST);
    }
    i++;
  }
  cairo_set_antialias(cr, CAIRO_ANTIALIAS_DEFAULT);
}

void vt_typing(U active) {
  if (!host.window || host.typing == (active != 0))
    return;
  if (active)
    host.typing = SDL_StartTextInput(host.window);
  else {
    SDL_StopTextInput(host.window);
    host.typing = false;
  }
  host.input[0] = 0;
}

U vt_input(uint8_t *out, size_t cap) {
  size_t n = strlen(host.input);
  if (!out || !cap)
    return 0;
  if (n > cap) {
    n = cap;
    while (n && ((unsigned char)host.input[n] & 192) == 128)
      n--;
  }
  memcpy(out, host.input, n);
  host.input[0] = 0;
  return n;
}

static U key(SDL_KeyboardEvent e) {
  switch (e.key) {
  case SDLK_BACKSPACE:
    return 8;
  case SDLK_TAB:
    return 9;
  case SDLK_RETURN:
  case SDLK_KP_ENTER:
    return 13;
  case SDLK_ESCAPE:
    return 27;
  case SDLK_UP:
    return 128;
  case SDLK_DOWN:
    return 129;
  case SDLK_LEFT:
    return 130;
  case SDLK_RIGHT:
    return 131;
  case SDLK_PAGEUP:
    return 132;
  case SDLK_PAGEDOWN:
    return 133;
  }
  if (host.typing || (e.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)))
    return 0;
  if (e.repeat && e.key != SDLK_J && e.key != SDLK_K && e.key != SDLK_H &&
      e.key != SDLK_L)
    return 0;
  if (e.key == SDLK_SLASH && (e.mod & SDL_KMOD_SHIFT))
    return '?';
  return e.key >= 32 && e.key <= 126 ? e.key : 0;
}

static U point(U origin, float x, float y) {
  if (x < 0 || y < 0 || x >= 50000 || y >= 50000)
    return 0;
  return origin + (U)(y * 100. / host.zoom) * 100000 +
         (U)(x * 100. / host.zoom);
}

static U translate(SDL_Event e) {
  switch (e.type) {
  case SDL_EVENT_QUIT:
  case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
    return 1;
  case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
  case SDL_EVENT_WINDOW_RESIZED:
  case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
    return 2;
  case SDL_EVENT_WINDOW_HIDDEN:
  case SDL_EVENT_WINDOW_MINIMIZED:
  case SDL_EVENT_WINDOW_OCCLUDED:
    host.held_keys = 0;
    return 5;
  case SDL_EVENT_WINDOW_FOCUS_LOST:
    host.held_keys = 0;
    break;
  case SDL_EVENT_WINDOW_SHOWN:
  case SDL_EVENT_WINDOW_EXPOSED:
  case SDL_EVENT_WINDOW_RESTORED:
  case SDL_EVENT_WINDOW_FOCUS_GAINED:
    return 6;
  case SDL_EVENT_KEY_DOWN:
    if (!e.key.repeat)
      host.held_keys++;
    return key(e.key);
  case SDL_EVENT_KEY_UP:
    if (host.held_keys > 0)
      host.held_keys--;
    break;
  case SDL_EVENT_TEXT_INPUT:
    if (host.typing && e.text.text) {
      SDL_strlcpy(host.input, e.text.text, sizeof host.input);
      return 136;
    }
    break;
  case SDL_EVENT_MOUSE_BUTTON_DOWN:
    if (e.button.button == SDL_BUTTON_LEFT)
      return point(10000000000, e.button.x, e.button.y);
    break;
  case SDL_EVENT_MOUSE_MOTION:
    return point(20000000000, e.motion.x, e.motion.y);
  case SDL_EVENT_MOUSE_WHEEL:
    if (e.wheel.y != 0)
      return e.wheel.y > 0 ? 134 : 135;
  }
  return 0;
}

U vt_event(U timeout_ms) {
  if (vt_ready_fd && vt_ready_fd() < 0 && timeout_ms == 1000)
    timeout_ms = 200;
  U deadline = SDL_GetTicks() + timeout_ms;
  for (;;) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      U code = translate(e);
      if (code)
        return code;
    }
    U now = SDL_GetTicks();
    if (host.retry && (!host.frames[0].owned_by_compositor ||
                       !host.frames[1].owned_by_compositor)) {
      host.retry = false;
      return 2;
    }
    if (now >= host.theme_check && (reload_palette() | reload_font()))
      return 2;
    // A compositor can hold the last frame until the next one arrives.
    // Keep both caches across samples, releasing the spare during long pauses.
    if (now >= host.previous_commit + 30000) {
      Frame *spare = host.frames + 1;
      if (!spare->owned_by_compositor && spare != host.drawing)
        discard(spare);
    }
    if (now >= deadline)
      return 0;
    if (wl_display_get_error(host.display))
      return 1;
    if (wl_display_prepare_read(host.display) != 0) {
      if (wl_display_dispatch_pending(host.display) < 0)
        return 1;
      continue;
    }
    struct pollfd fds[2] = {{wl_display_get_fd(host.display), POLLIN, 0},
                            {vt_ready_fd ? vt_ready_fd() : -1, POLLIN, 0}};
    if (wl_display_flush(host.display) < 0) {
      if (errno != EAGAIN) {
        wl_display_cancel_read(host.display);
        return 1;
      }
      fds[0].events |= POLLOUT;
    }
    U next = deadline < host.theme_check ? deadline : host.theme_check;
    if (host.held_keys > 0 && next > now + 16)
      next = now + 16;
    nfds_t nfds = fds[1].fd >= 0 ? 2 : 1;
    int res = poll(fds, nfds, (int)(next - now));
    int err = res < 0 ? errno : 0;
    if (res > 0 && (fds[0].revents & POLLIN)) {
      if (wl_display_read_events(host.display) < 0)
        return 1;
      if (wl_display_dispatch_pending(host.display) < 0)
        return 1;
    } else {
      wl_display_cancel_read(host.display);
    }
    if (res < 0 && err != EINTR)
      return 1;
    if (res > 0 && (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)))
      return 1;
    if (res > 0 && nfds == 2 && (fds[1].revents & POLLIN)) {
      if (vt_ready_ack)
        vt_ready_ack();
      while (SDL_PollEvent(&e)) {
        U code = translate(e);
        if (code)
          return code;
      }
      return 0;
    }
  }
}
