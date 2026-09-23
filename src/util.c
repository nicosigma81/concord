#include <ctype.h>

#include "util.h"

inline void *MallocChecked(size_t n) {

  void *ptr = malloc(n);
  if (ptr == NULL && n != 0) {
    fprintf(stderr, "malloc_chk: cannot allocate space.\n");
    abort();
  }

  return ptr;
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
