#ifndef BASE_H
#define BASE_H

#include <stdlib.h>

/* ----- Color ----- */
#define WHITE ((RGBd_t){.r = 1.0f, .g = 1.0f, .b = 1.0f})
#define BLACK ((RGBd_t){.r = 0.0f, .g = 0.0f, .b = 0.0f})
#define BLUE ((RGBd_t){.r = 0.0f, .g = 0.0f, .b = 1.0f})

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
