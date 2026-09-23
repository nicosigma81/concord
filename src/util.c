#include <ctype.h>

#include "logging.h"
#include "util.h"

inline void *MallocChecked(size_t n) {

  void *ptr = malloc(n);
  if (ptr == NULL && n != 0) {
    fprintf(stderr, "malloc_chk: cannot allocate space.\n");
    abort();
  }

  return ptr;
}

inline void MemoryArenaInit(memory_arena_t *arena, size_t cap) {

  arena->capacity = cap;
  arena->base = MallocChecked(cap);
  arena->top = arena->base;
}

void MemoryArenaFree(memory_arena_t *arena) { free(arena->base); }

void *MemoryArenaPush(memory_arena_t *arena, size_t bytes) {

  if (arena->top - arena->base >= arena->capacity - bytes)
    return NULL;

  void *top = arena->top;
  arena->top += bytes;
  return top;
}

void MemoryArenaPop(memory_arena_t *arena, size_t bytes) {

  if (bytes >= arena->top - arena->base) {
    LOG_ERR("Memory arena underflow!\n");
    return;
  }

  arena->top -= bytes;
}

inline void PrintEscaped(const char *buf, const int len) {
  for (int i = 0; i < len; i++) {
    if (iscntrl(buf[i])) {
      printf("^%c", 0x40 ^ buf[i]);
    } else {
      putchar(buf[i]);
    }
  }
  putchar('\n');
}
