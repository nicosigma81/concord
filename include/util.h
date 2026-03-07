#ifndef UTIL_H
#define UTIL_H

#include <stdio.h>
#include <stdlib.h>

/* ----- Memory ----- */
void *malloc_chk(size_t n);

/* ----- Misc ----- */
void print_escaped(const char *buf, const int len);

#endif
