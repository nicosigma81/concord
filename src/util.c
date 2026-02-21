#include "util.h"

void *malloc_chk(size_t n) {

  void *ptr = malloc(n);
  if (ptr == NULL && n != 0) {
    fprintf(stderr, "malloc_chk: cannot allocate space.\n");
    abort();
  }

  return ptr;
}
