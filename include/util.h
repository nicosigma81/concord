#ifndef UTIL_H
#define UTIL_H

#include <stdio.h>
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

/* ----- Memory ----- */
void *MallocChecked(size_t n);

/* ----- Misc ----- */
void PrintEscaped(const char *buf, const int len);

#endif
