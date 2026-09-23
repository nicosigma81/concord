#ifndef UTIL_H
#define UTIL_H

#include <stdio.h>
#include <stdlib.h>

/* ----- Color ----- */
#define COLOR_RGB_WHITE ((color_rgb_t){.r = 1.0f, .g = 1.0f, .b = 1.0f})
#define COLOR_RGB_BLACK ((color_rgb_t){.r = 0.0f, .g = 0.0f, .b = 0.0f})
#define COLOR_RGB_BLUE ((color_rgb_t){.r = 0.0f, .g = 0.0f, .b = 1.0f})

typedef struct {
  double r;
  double g;
  double b;
} color_rgb_t;

/* ----- Geometry ----- */
typedef struct {
  double x;
  double y;
} vec2_t;

typedef struct {
  double x;
  double y;
  double w;
  double h;
} rect_t;

/* ----- Memory ----- */
void *MallocChecked(size_t n);

typedef struct {

  void *base;
  void *top;
  size_t capacity;

} memory_arena_t;

void MemoryArenaInit(memory_arena_t *arena, size_t cap);
void MemoryArenaFree(memory_arena_t *arena);

void *MemoryArenaPush(memory_arena_t *arena, size_t bytes);
void MemoryArenaPop(memory_arena_t *arena, size_t bytes);

/* ----- Misc ----- */
void PrintEscaped(const char *buf, const int len);

#endif
