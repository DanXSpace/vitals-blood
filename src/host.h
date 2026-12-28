#ifndef VITALS_HOST_H
#define VITALS_HOST_H
#include <stddef.h>
#include <stdint.h>

uint64_t vt_start(void);
void vt_finish(void);

void vt_zoom(uint64_t percent);
void vt_typing(uint64_t active);
uint64_t vt_event(uint64_t timeout_ms);
uint64_t vt_input(uint8_t *out, size_t capacity);

uint64_t vt_begin(void);
uint64_t vt_height(void);
void vt_box(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint64_t colour);
void vt_text(uint64_t x, uint64_t y, uint64_t size, uint64_t colour,
             const uint8_t *utf8, size_t length);
void vt_plot(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint64_t colour,
             const uint64_t *samples, size_t count, uint64_t next);
void vt_icon(uint64_t x, uint64_t y, uint64_t size, uint64_t colour,
             const uint8_t *name, size_t length);
void vt_guard(void);
uint64_t vt_seen(void);
void vt_present(void);
#endif
