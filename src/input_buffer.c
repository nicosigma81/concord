#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include "input_buffer.h"
#include "logging.h"
#include "util.h"

static int g_crow;
static int g_ccol;

static int g_nrows;
static int g_ncols;
static size_t g_sbuf_size;

static int g_top_row;
static uint32_t *g_sbuf;

inline void input_buf_init(const int nrows, const int ncols) {
  g_crow = 0;
  g_ccol = 0;

  g_ncols = ncols;
  g_nrows = nrows;
  g_top_row = 0;

  g_sbuf_size = g_nrows * (g_ncols + 1);
  g_sbuf = malloc_chk(g_sbuf_size * sizeof(uint32_t));
  memset(g_sbuf, 0, g_sbuf_size);
}

inline void input_buf_free() { free(g_sbuf); }

inline int input_buf_read_bytes(int fd) {

  size_t bufsz = 1024;
  char *linebuf = malloc_chk(bufsz);

  ssize_t bytes_read;
  if ((bytes_read = read(fd, linebuf, bufsz)) <= 0) {
    return -1;
  }

  LOG_MESSAGE(LOG_INFO, "Read %lu bytes.", bytes_read);

  // This is TERRIBLE but works for now
  for (int i = 0; i < bytes_read; i++) {
    input_buf_push_codepoint(linebuf[i]);
  }

  return bytes_read;
}

static inline int get_idx(int row, int col) {
  return col + g_ncols * ((row + g_top_row) % g_nrows);
}

inline uint32_t input_buf_at(int row, int col) {
  return g_sbuf[get_idx(row, col)];
}

inline void input_buf_push_codepoint(uint32_t codepoint) {

  if (codepoint == (uint32_t)'\b') {
    if (g_ccol > 0) {
      g_ccol--;
    }
    return;
  }

  if (codepoint == (uint32_t)'\r') {
    g_ccol = 0;
    return;
  }

  if (codepoint == (uint32_t)'\n') {
    if (g_crow + 1 < g_nrows) {
      g_crow++;
    } else {
      g_top_row++;
    }
    return;
  }

  int idx = get_idx(g_crow, g_ccol);
  g_sbuf[idx] = codepoint;
  LOG_MESSAGE(LOG_DEBUG, "Input buffer: '%c' written at (%d,%d)", codepoint,
              g_ccol, g_crow);

  // TODO: Wrap
  if (g_ccol < g_ncols - 1) {
    g_ccol++;
  }
}
