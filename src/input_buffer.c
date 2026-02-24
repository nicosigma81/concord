#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include "input_buffer.h"
#include "logging.h"
#include "util.h"

/* ----- Buffer stuff ----- */
#define TAB_WIDTH 4

static inline void _clear_buf(struct input_buffer *ibuf) {
  memset(ibuf->sbuf, 0, ibuf->sbuf_size);
}

inline void input_buf_init(struct input_buffer *ibuf, const int nrows,
                           const int ncols) {
  ibuf->crow = 0;
  ibuf->ccol = 0;

  ibuf->ncols = ncols;
  ibuf->nrows = nrows;
  ibuf->top_row = 0;

  ibuf->sbuf_size = ibuf->nrows * (ibuf->ncols + 1) * sizeof(uint32_t);
  ibuf->sbuf = malloc_chk(ibuf->sbuf_size);
  _clear_buf(ibuf);
}

inline void input_buf_free(struct input_buffer *ibuf) { free(ibuf->sbuf); }

static inline int _get_idx(struct input_buffer *ibuf, int row, int col) {
  int stride = ibuf->ncols + 1;
  int start_row = row + ibuf->top_row;
  return col + stride * (start_row % ibuf->nrows);
}

inline uint32_t input_buf_at(struct input_buffer *ibuf, int row, int col) {
  int idx = _get_idx(ibuf, row, col);
  assert(idx >= 0 && idx < ibuf->sbuf_size);
  return ibuf->sbuf[idx];
}

inline void input_buffer_push_codepoint(struct input_buffer *ibuf,
                                        uint32_t codepoint) {
  int idx = _get_idx(ibuf, ibuf->crow, ibuf->ccol);
  ibuf->sbuf[idx] = codepoint;
  LOG_MESSAGE(LOG_DEBUG, "Input buffer: '%c' written at (%d,%d)", codepoint,
              ibuf->ccol, ibuf->crow);

  if (ibuf->ccol < ibuf->ncols - 1) {
    // TODO: Wrap line instead of doing this
    ibuf->ccol++;
  }
}

inline void input_buffer_set_cursor_pos(struct input_buffer *ibuf, int row,
                                        int col) {
  if (row < 0)
    row = 0;
  if (row > ibuf->nrows)
    row = ibuf->nrows;

  if (col < 0)
    col = 0;
  if (col > ibuf->ncols)
    col = ibuf->ncols;

  ibuf->crow = row;
  ibuf->ccol = col;
}

inline void input_buffer_move_cursor_back(struct input_buffer *ibuf) {
  if (ibuf->ccol > 0) {
    ibuf->ccol--;
  }
}

inline void input_buffer_next_tab(struct input_buffer *ibuf) {
  int next_stop = (ibuf->ccol / TAB_WIDTH) * TAB_WIDTH;
  if (next_stop < ibuf->ncols) {
    ibuf->ccol = next_stop;
  }
}

inline void input_buffer_return_carridge(struct input_buffer *ibuf) {
  ibuf->ccol = 0;
}

inline void input_buffer_linefeed(struct input_buffer *ibuf) {
  if (ibuf->crow < ibuf->nrows - 1) {
    ibuf->crow++;
  } else {
    // Clear next row for use, since this is a circular buffer
    if (ibuf->crow == ibuf->nrows - 1) {
      memset(&ibuf->sbuf[_get_idx(ibuf, ibuf->crow + 1, 0)], 0, ibuf->ncols);
    }
    ibuf->top_row = (ibuf->top_row + 1) % ibuf->nrows;
  }
}

inline void input_buffer_form_feed(struct input_buffer *ibuf) {
  ibuf->top_row = 0;
  _clear_buf(ibuf);
}

inline void input_buffer_clear(struct input_buffer *ibuf) { _clear_buf(ibuf); }

inline void input_buffer_erase_to_end(struct input_buffer *ibuf) {
  // Erase from cursor until end of screen
  size_t cursor_idx = _get_idx(ibuf, ibuf->crow, ibuf->ccol);
  memset(&ibuf->sbuf[cursor_idx], 0, ibuf->sbuf_size - cursor_idx);
}

inline void input_buffer_erase_to_beginning(struct input_buffer *ibuf) {
  // Erase from cursor until beginning of screen
  size_t cursor_idx = _get_idx(ibuf, ibuf->crow, ibuf->ccol);
  memset(ibuf->sbuf, 0, cursor_idx + 1);
}

inline void input_buffer_erase_to_end_of_line(struct input_buffer *ibuf) {
  // Erase from cursor until end of line
  size_t cursor_idx = _get_idx(ibuf, ibuf->crow, ibuf->ccol);
  memset(&ibuf->sbuf[cursor_idx], 0, ibuf->ncols - ibuf->ccol);
}

inline void input_buffer_erase_to_start_of_line(struct input_buffer *ibuf) {
  // Erase from cursor until beginning of line
  size_t cur_idx = _get_idx(ibuf, ibuf->crow, ibuf->ccol);
  memset(&ibuf->sbuf[cur_idx], 0, ibuf->ccol + 1);
}

inline void input_buffer_erase_line(struct input_buffer *ibuf) {
  // Erase entire line
  size_t startl_idx = _get_idx(ibuf, ibuf->crow, 0);
  memset(&ibuf->sbuf[startl_idx], 0, ibuf->ncols);
}
