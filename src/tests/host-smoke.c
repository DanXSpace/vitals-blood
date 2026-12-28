#include "../host.h"
#include <SDL3/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void expect_event(uint64_t code) {
  uint64_t end = SDL_GetTicks() + 500;
  while (SDL_GetTicks() < end) {
    uint64_t event = vt_event(15);
    if (event == code)
      return;
    assert(event != 1);
  }
  fprintf(stderr, "missing event %lu\n", code);
  abort();
}
static void key(SDL_Keycode code, SDL_Keymod mod, uint64_t expected) {
  SDL_Event e;
  SDL_zero(e);
  e.type = SDL_EVENT_KEY_DOWN;
  e.key.key = code;
  e.key.mod = mod;
  assert(SDL_PushEvent(&e));
  expect_event(expected);
}

int main(void) {
  assert(vt_start());
  assert(!strcmp(SDL_GetCurrentVideoDriver(), "wayland"));
  uint64_t width = vt_begin();
  assert(width > 0 && vt_height() > 0);
  uint64_t graph[] = {10, 0, 100, UINT64_MAX, 86, 52, 22};
  const uint8_t text[] = "Vitals   /   Wayland smoke test";
  vt_box(0, 0, width, 50, 8);
  vt_text(10, 28, 16, 1, text, sizeof text - 1);
  vt_icon(15, 180, 32, 7, (const uint8_t *)"chromium", 8);
  vt_icon(55, 180, 32, 3, (const uint8_t *)"../../bad", 9);
  vt_plot(10, 60, width - 20, 100, 2, graph, 7, 3);
  vt_guard();
  assert(!vt_seen());
  vt_present();
  for(int i=0;i<80&&!vt_seen();i++)vt_event(10);
  assert(vt_seen());
  key(SDLK_F, 0, 'f');
  key(SDLK_SLASH, SDL_KMOD_SHIFT, '?');
  key(SDLK_DOWN, 0, 129);
  key(SDLK_PAGEUP, 0, 132);
  vt_typing(1);
  SDL_Event input;
  SDL_zero(input);
  input.type = SDL_EVENT_TEXT_INPUT;
  input.text.text = "cpu:>20";
  assert(SDL_PushEvent(&input));
  expect_event(136);
  uint8_t out[24] = {0};
  assert(vt_input(out, sizeof out) == 7);
  assert(!strcmp((char *)out, "cpu:>20"));
  key(SDLK_ESCAPE, 0, 27);
  vt_typing(0);
  vt_zoom(125);
  SDL_Event click;
  SDL_zero(click);
  click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  click.button.x = 50;
  click.button.y = 60;
  click.button.button = SDL_BUTTON_LEFT;
  assert(SDL_PushEvent(&click));
  expect_event(10000000000 + 48 * 100000 + 40);
  SDL_Event close;
  SDL_zero(close);
  close.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
  assert(SDL_PushEvent(&close));
  expect_event(1);
  vt_finish();
  puts("PASS native Wayland launch, drawing, key, UTF-8 input, scaled pointer, "
       "close");
}
