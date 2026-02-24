#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include "input_buffer.h"
#include "logging.h"
#include "util.h"

inline void input_buf_init(struct input_buffer *ibuf, const int nrows,
                           const int ncols) {
  ibuf->crow = 0;
  ibuf->ccol = 0;

  ibuf->ncols = ncols;
  ibuf->nrows = nrows;
  ibuf->top_row = 0;

  ibuf->sbuf_size = ibuf->nrows * (ibuf->ncols + 1);
  size_t sbuf_size_bytes = ibuf->sbuf_size * sizeof(uint32_t);
  ibuf->sbuf = malloc_chk(sbuf_size_bytes);
  memset(ibuf->sbuf, 0, sbuf_size_bytes);
}

inline void input_buf_free(struct input_buffer *ibuf) { free(ibuf->sbuf); }

inline int input_buf_read_bytes(struct input_buffer *ibuf, int fd) {

  size_t bufsz = 1024;
  char *linebuf = malloc_chk(bufsz);

  ssize_t bytes_read;
  if ((bytes_read = read(fd, linebuf, bufsz)) <= 0) {
    return -1;
  }

  LOG_MESSAGE(LOG_INFO, "Read %lu bytes.", bytes_read);

  // This is TERRIBLE but works for now
  for (int i = 0; i < bytes_read; i++) {
    input_buf_push_codepoint(ibuf, linebuf[i]);
  }

  return bytes_read;
}

static inline int get_idx(struct input_buffer *ibuf, int row, int col) {
  return col + ibuf->ncols * ((row + ibuf->top_row) % ibuf->nrows);
}

inline uint32_t input_buf_at(struct input_buffer *ibuf, int row, int col) {
  return ibuf->sbuf[get_idx(ibuf, row, col)];
}

inline void input_buf_push_codepoint(struct input_buffer *ibuf,
                                     uint32_t codepoint) {

  if (codepoint == (uint32_t)'\b') {
    if (ibuf->ccol > 0) {
      ibuf->ccol--;
    }
    return;
  }

  if (codepoint == (uint32_t)'\r') {
    ibuf->ccol = 0;
    return;
  }

  if (codepoint == (uint32_t)'\n') {
    if (ibuf->crow < ibuf->nrows - 1) {
      ibuf->crow++;
    } else {
      ibuf->top_row = (ibuf->top_row + 1) % ibuf->nrows;
    }
    return;
  }

  int idx = get_idx(ibuf, ibuf->crow, ibuf->ccol);
  ibuf->sbuf[idx] = codepoint;
  LOG_MESSAGE(LOG_DEBUG, "Input buffer: '%c' written at (%d,%d)", codepoint,
              ibuf->ccol, ibuf->crow);

  // TODO: Wrap
  if (ibuf->ccol < ibuf->ncols - 1) {
    ibuf->ccol++;
  }
}
