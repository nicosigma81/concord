#include <stdint.h>

#include "util.h"

void *malloc_chk(size_t n) {

  void *ptr = malloc(n);
  if (ptr == NULL && n != 0) {
    fprintf(stderr, "malloc_chk: cannot allocate space.\n");
    abort();
  }

  return ptr;
}

// Wrote this function by accident. Might be useful at some point?
int get_random_string(int *len, char **str) {
  int _len = (lrand48() + 5) % 30;
  char *_str = malloc(_len);
  if (_str == NULL) {
    return -1;
  }

  int idx = 0;
  while (idx < _len) {
    uint32_t rnum = lrand48();
    for (int byte = 0; byte < 4; byte++) {
      _str[idx++] = 0xff & (rnum << (8 * byte));
    }
  }

  *len = _len;
  *str = _str;
  return 0;
}
