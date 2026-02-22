#include <string.h>

#include "base.h"
#include "util.h"

void string_init(string_t *str, size_t n) {
  str->len = n + 1;
  str->bytes = malloc_chk(n + 1);
}

void string_copy(string_t *dest, string_t *src) {
  dest->len = src->len;
  memcpy(dest->bytes, src->bytes, src->len);
}

void string_from_cstr(string_t *str, const char *cstr) {
  str->len = strlen(cstr);
  str->bytes = malloc_chk(str->len + 1);
  memcpy(str->bytes, cstr, str->len + 1);
}

void string_from_bytes(string_t *str, const size_t num, const char *bytes) {
  str->len = num;
  str->bytes = malloc_chk(num + 1);
  memcpy(str->bytes, bytes, num);
  str->bytes[num] = '\0';
}

void string_as_view(string_t *str, char *cstr) {
  str->len = strlen(cstr);
  str->bytes = cstr;
}

void string_free(string_t *str) { free(str->bytes); }
