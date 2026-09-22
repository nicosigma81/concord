#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include "input_buffer.h"
#include "logging.h"
#include "util.h"

/* ----- Buffer stuff ----- */
#define TAB_WIDTH 4

inline void input_buf_init(struct input_buffer *ibuf, const int nrows,
                           const int ncols) {
  ibuf->ncols = ncols;
  ibuf->nrows = nrows;

  ibuf->crow = 0;
  ibuf->ccol = 0;

  // FIXME: Make num_lines adjustable (this is the scrollback buffer size)
  ibuf->num_lines = nrows;
  ibuf->top_line = 0;
  ibuf->current_line = 0;

  size_t lbuf_size = ibuf->num_lines * sizeof(uint32_t);
  ibuf->line_lens = malloc_chk(lbuf_size);
  ibuf->lines = malloc_chk(lbuf_size);

  memset(ibuf->line_lens, 0, lbuf_size);
  memset(ibuf->lines, 0, lbuf_size);

  ibuf->write_pos = 0;
  ibuf->sbuf_size = 2 * nrows * (ncols + 1) * sizeof(uint32_t);
  ibuf->sbuf = malloc_chk(ibuf->sbuf_size);
  memset(ibuf->sbuf, 0, ibuf->sbuf_size);
}

inline void input_buf_free(struct input_buffer *ibuf) {
  free(ibuf->line_lens);
  free(ibuf->lines);
  free(ibuf->sbuf);
}

inline uint32_t input_buf_at(struct input_buffer *ibuf, int row, int col) {

  int line_idx = (ibuf->top_line + row) % ibuf->num_lines;
  if (col >= ibuf->line_lens[line_idx]) {
    return 0;
  }

  int buf_idx = (ibuf->lines[line_idx] + col) % ibuf->sbuf_size;
  if (buf_idx >= ibuf->write_pos) {
    return 0;
  }

  return ibuf->sbuf[buf_idx];
}

inline void input_buffer_push_codepoint(struct input_buffer *ibuf,
                                        uint32_t codepoint) {

  ibuf->sbuf[ibuf->write_pos] = codepoint;
  ibuf->write_pos = (ibuf->write_pos + 1) % ibuf->sbuf_size;
  ++ibuf->line_lens[ibuf->current_line];

  ibuf->ccol = ibuf->line_lens[ibuf->current_line];
  if (ibuf->ccol >= ibuf->ncols) {
    ibuf->ccol = ibuf->ncols - 1;
  }

  LOG_MESSAGE(LOG_DEBUG, "Input buffer: '%c' written at (%d,%d)", codepoint,
              ibuf->ccol, ibuf->crow);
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
    --ibuf->ccol;
  }
}

inline void input_buffer_next_tab(struct input_buffer *ibuf) {
  int next_stop = (ibuf->ccol / TAB_WIDTH) * TAB_WIDTH;
  if (next_stop < ibuf->ncols) {
    ibuf->ccol = next_stop;
  }
}

inline void input_buffer_backspace(struct input_buffer *ibuf) {

  // TODO: Should this be handled by renderer?
  if (ibuf->line_lens[ibuf->current_line] == 0) {
    return;
  }

  ibuf->write_pos = (ibuf->write_pos - 1) % ibuf->sbuf_size;

  --ibuf->line_lens[ibuf->current_line];
  if (ibuf->ccol > 0) {
    --ibuf->ccol;
  }
}

inline void input_buffer_return_carridge(struct input_buffer *ibuf) {
  ibuf->ccol = 0;
}

inline void input_buffer_linefeed(struct input_buffer *ibuf) {

  ibuf->current_line = (ibuf->current_line + 1) % ibuf->num_lines;
  if ((ibuf->top_line + ibuf->nrows) % ibuf->num_lines == ibuf->current_line) {
    ibuf->top_line = (ibuf->top_line + 1) % ibuf->num_lines;
  }

  ++ibuf->crow;
  if (ibuf->crow >= ibuf->nrows) {
    ibuf->crow = ibuf->nrows - 1;
  }

  ibuf->lines[ibuf->current_line] = ibuf->write_pos % ibuf->sbuf_size;
  ibuf->line_lens[ibuf->current_line] = 0;
}

inline void input_buffer_form_feed(struct input_buffer *ibuf) {
  LOG_ERR("Not implemented.");
  abort();
}

inline void input_buffer_clear_screen(struct input_buffer *ibuf) {
  for (int i = 0; i < ibuf->nrows; ++i) {
    int next_line_idx = (ibuf->top_line + i) % ibuf->num_lines;
    ibuf->line_lens[next_line_idx] = 0;
  }
}

inline void input_buffer_erase_to_end(struct input_buffer *ibuf) {
  // Erase from cursor until end of screen
  int line_idx = (ibuf->top_line + ibuf->crow) % ibuf->num_lines;
  ibuf->line_lens[line_idx] = ibuf->ccol;

  int lines_remaining = ibuf->nrows - ibuf->crow + 1;
  for (int i = 0; i < lines_remaining; ++i) {
    int next_line_idx = (line_idx + i) % ibuf->num_lines;
    ibuf->line_lens[next_line_idx] = 0;
  }
}

inline void input_buffer_erase_to_beginning(struct input_buffer *ibuf) {
  // Erase from cursor until beginning of screen
  int line_idx = (ibuf->top_line + ibuf->crow) % ibuf->num_lines;
  ibuf->line_lens[line_idx] -= ibuf->ccol;
  ibuf->lines[line_idx] = ibuf->ccol;

  int lines_remaining = ibuf->crow;
  for (int i = 0; i < lines_remaining; ++i) {
    int next_line_idx = (ibuf->top_line + i) % ibuf->num_lines;
    ibuf->line_lens[next_line_idx] = 0;
  }
}

inline void input_buffer_erase_to_end_of_line(struct input_buffer *ibuf) {
  // Erase from cursor until end of line
  int line_idx = (ibuf->top_line + ibuf->crow) % ibuf->num_lines;
  ibuf->line_lens[line_idx] = ibuf->ccol;
}

inline void input_buffer_erase_to_start_of_line(struct input_buffer *ibuf) {
  // Erase from cursor until beginning of line
  int line_idx = (ibuf->top_line + ibuf->crow) % ibuf->num_lines;
  ibuf->line_lens[line_idx] -= ibuf->ccol;
  ibuf->lines[line_idx] = ibuf->ccol;
}

inline void input_buffer_erase_line(struct input_buffer *ibuf) {
  // Erase entire line
  int line_idx = (ibuf->top_line + ibuf->crow) % ibuf->num_lines;
  ibuf->line_lens[line_idx] = 0;
}
