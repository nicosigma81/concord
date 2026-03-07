#ifndef BASE_H
#define BASE_H

#include <stdlib.h>

typedef struct {
  double r;
  double g;
  double b;
} RGBd_t;

typedef struct {
  double r;
  double g;
  double b;
  double a;
} RGBAd_t;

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

/* ----- String Utilities ----- */
// NOTE: These have never been used for anything...
typedef struct {
  size_t len;
  char *bytes;
} string_t;

void string_init(string_t *str, size_t n);
void string_copy(string_t *dest, string_t *src);

void string_from_cstr(string_t *str, const char *cstr);
void string_from_bytes(string_t *str, const size_t num, const char *bytes);
void string_as_view(string_t *str, char *cstr);

void string_free(string_t *str);

#endif
