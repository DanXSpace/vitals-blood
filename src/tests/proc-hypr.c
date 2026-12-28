// Opt-in smoke test. Only ever requests focus for this process's windows.
#include "../processes.h"
#include <SDL3/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void paint(SDL_Window *win) {
  SDL_Surface *surface = SDL_GetWindowSurface(win);
  assert(surface);
  assert(SDL_FillSurfaceRect(surface, NULL,
                             SDL_MapSurfaceRGB(surface, 30, 40, 50)));
  assert(SDL_UpdateWindowSurface(win));
}

static void settle(void) {
  for (int i = 0; i < 15; i++) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
    }
    SDL_Delay(16);
  }
}

int main(void) {
  assert(SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "wayland"));
  assert(SDL_Init(SDL_INIT_VIDEO));
  SDL_Window *a = SDL_CreateWindow("Vitals A", 400, 250, 0);
  assert(a);
  paint(a);
  settle();
  SDL_Window *b = SDL_CreateWindow("Vitals B", 400, 250, 0);
  assert(b);
  paint(b);
  settle();
  proc_collect();
  proc_publish();
  proc_acquire();
  uint64_t row = UINT64_MAX;
  for (uint64_t i = 0; i < vt_count(); i++) {
    if (vt_field(i, PF_PID, 0) == (uint64_t)getpid() &&
        vt_field(i, PF_GROUP, 0))
      row = i;
  }
  assert(row < vt_count() && vt_field(row, PF_WINDOWS, 0) == 2);
  uint8_t name[96];
  uint64_t target = UINT64_MAX;
  for (uint64_t i = 0; i < 2; i++) {
    vt_string(row, PS_TITLE, i, name, sizeof name);
    if (!strcmp((char *)name, "Vitals A"))
      target = i;
  }
  assert(target < 2);
  if (SDL_GetKeyboardFocus() != b) {
    assert(vt_action(row, 1-target, PA_FOCUS));
    settle();
  }
  assert(SDL_GetKeyboardFocus() == b);
  assert(vt_action(row, target, PA_FOCUS));
  bool focused = false;
  for (int i = 0; i < 30 && !focused; i++) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_EVENT_WINDOW_FOCUS_GAINED &&
          e.window.windowID == SDL_GetWindowID(a))
        focused = true;
    }
    SDL_Delay(8);
  }
  assert(focused);
  SDL_DestroyWindow(a);
  settle();
  assert(!vt_action(row, target, PA_FOCUS));
  SDL_DestroyWindow(b);
  proc_shutdown();
  SDL_Quit();
  puts("ok: switched focus to exact test window, then rejected closed target");
}
