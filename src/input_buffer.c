#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include "input_buffer.h"
#include "logging.h"
#include "util.h"

// FIXME: Make these adjustable
#define SCROLLBACK_SIZE 128
#define BUFFER_SIZE 32768

inline void InputBufferInit(struct input_buffer *ibuf, const int nrows,
                            const int ncols, memory_arena_t *mem) {
  ibuf->ncols = ncols;
  ibuf->nrows = nrows;

  ibuf->current_row = 0;
  ibuf->current_offset = 0;

  ibuf->num_lines = SCROLLBACK_SIZE;
  ibuf->top_line = 0;
  ibuf->last_line = 0;

  size_t lbuf_size = ibuf->num_lines * sizeof(uint32_t);
  ibuf->line_lens = MemoryArenaPush(mem, lbuf_size);
  ibuf->lines = MemoryArenaPush(mem, lbuf_size);

  memset(ibuf->line_lens, 0, lbuf_size);
  memset(ibuf->lines, 0, lbuf_size);

  ibuf->write_pos = 0;
  ibuf->sbuf_len = BUFFER_SIZE;
  ibuf->sbuf_size = ibuf->sbuf_len * sizeof(uint8_t);
  ibuf->sbuf = MemoryArenaPush(mem, ibuf->sbuf_size);
  memset(ibuf->sbuf, 0, ibuf->sbuf_size);
}

inline void InputBufferFree(struct input_buffer *ibuf, memory_arena_t *mem) {

  size_t lbuf_size = ibuf->num_lines * sizeof(uint32_t);
  MemoryArenaPop(mem, ibuf->sbuf_size);
  MemoryArenaPop(mem, lbuf_size);
  MemoryArenaPop(mem, lbuf_size);
}

inline void InputBufferResize(struct input_buffer *ibuf, int nrows, int ncols) {

  if (nrows < ibuf->nrows &&
      (ibuf->top_line + ibuf->nrows - 1) % ibuf->num_lines == ibuf->last_line) {
    ibuf->top_line = (ibuf->top_line + ibuf->nrows - nrows) % ibuf->num_lines;
  }
  ibuf->ncols = ncols;
  ibuf->nrows = nrows;
}

inline uint8_t InputBufferGetAt(struct input_buffer *ibuf, int row,
                                int offset) {

  uint32_t line_idx = (ibuf->top_line + row) % ibuf->num_lines;
  uint32_t buf_idx = (ibuf->lines[line_idx] + offset) % ibuf->sbuf_len;
  assert(buf_idx >= 0);

  if ((line_idx > ibuf->last_line && line_idx <= ibuf->top_line) ||
      offset >= ibuf->line_lens[line_idx]) {
    return 0;
  }

  assert(buf_idx >= 0 && buf_idx < ibuf->sbuf_len);
  return ibuf->sbuf[buf_idx];
}

inline void InputBufferPushByte(struct input_buffer *ibuf, uint8_t byte) {

  // Set the write position to correspond to the cursor position
  uint32_t line_idx = (ibuf->top_line + ibuf->current_row) % ibuf->num_lines;
  uint32_t buf_idx =
      (ibuf->lines[line_idx] + ibuf->current_offset) % ibuf->sbuf_len;
  ibuf->write_pos = buf_idx;

  // Write the byte to the buffer and advance the write pointer forward
  assert(ibuf->write_pos >= 0 && ibuf->write_pos < ibuf->sbuf_len);
  ibuf->sbuf[ibuf->write_pos] = byte;
  ibuf->write_pos = (ibuf->write_pos + 1) % ibuf->sbuf_len;

  // Advance the cursor forward one column, and update line length accordingly
  if (ibuf->current_offset >= ibuf->line_lens[line_idx]) {
    ++ibuf->line_lens[line_idx];
  }

  ++ibuf->current_offset;
  if (ibuf->current_offset >= ibuf->ncols) {
    ibuf->current_offset = ibuf->ncols - 1;
  }

  LOG_MESSAGE(LOG_LEVEL_DEBUG, "Input buffer: '%c' written at (%d,%d)", byte,
              ibuf->current_offset, ibuf->current_row);
}

inline void InputBufferSetCursorPos(struct input_buffer *ibuf, int row,
                                    int col) {
  if (row < 0)
    row = 0;
  if (row >= ibuf->nrows)
    row = ibuf->nrows - 1;

  if (col < 0)
    col = 0;
  if (col >= ibuf->ncols)
    col = ibuf->ncols - 1;

  ibuf->current_row = row;
  ibuf->current_offset = col;

  LOG_MESSAGE(LOG_LEVEL_DEBUG, "Input buffer: Cursor moved to (%d,%d)",
              ibuf->current_offset, ibuf->current_row);
}

inline void InputBufferMoveCursorBack(struct input_buffer *ibuf) {
  if (ibuf->current_offset > 0) {
    --ibuf->current_offset;
  }
}

inline void InputBufferReturnCarridge(struct input_buffer *ibuf) {
  ibuf->current_offset = 0;
}

inline void InputBufferLineFeed(struct input_buffer *ibuf) {

  ibuf->last_line = (ibuf->last_line + 1) % ibuf->num_lines;
  if ((ibuf->top_line + ibuf->nrows) % ibuf->num_lines == ibuf->last_line) {
    ibuf->top_line = (ibuf->top_line + 1) % ibuf->num_lines;
  }

  ++ibuf->current_row;
  if (ibuf->current_row >= ibuf->nrows) {
    ibuf->current_row = ibuf->nrows - 1;
  }

  assert(ibuf->write_pos >= 0 && ibuf->write_pos < ibuf->sbuf_len);

  ibuf->lines[ibuf->last_line] = ibuf->write_pos;
  ibuf->line_lens[ibuf->last_line] = 0;
}

inline void InputBufferFormFeed(struct input_buffer *ibuf) {
  LOG_ERR("Not implemented.");
  abort();
}

inline void InputBufferClearScreen(struct input_buffer *ibuf) {
  // FIXME: This breaks display when called
  for (int i = 0; i < ibuf->nrows; ++i) {
    int next_line_idx = (ibuf->top_line + i) % ibuf->num_lines;
    ibuf->line_lens[next_line_idx] = 0;
  }
}

inline void InputBufferEraseToEnd(struct input_buffer *ibuf) {
  // Erase from cursor until end of screen
  int line_idx = (ibuf->top_line + ibuf->current_row) % ibuf->num_lines;
  ibuf->line_lens[line_idx] = ibuf->current_offset;

  int lines_remaining = ibuf->nrows - ibuf->current_row + 1;
  for (int i = 0; i < lines_remaining; ++i) {
    int next_line_idx = (line_idx + i) % ibuf->num_lines;
    ibuf->line_lens[next_line_idx] = 0;
  }
}

inline void InputBufferEraseToBeginning(struct input_buffer *ibuf) {
  // Erase from cursor until beginning of screen
  int line_idx = (ibuf->top_line + ibuf->current_row) % ibuf->num_lines;
  ibuf->line_lens[line_idx] -= ibuf->current_offset;
  ibuf->lines[line_idx] = ibuf->current_offset;

  int lines_remaining = ibuf->current_row;
  for (int i = 0; i < lines_remaining; ++i) {
    int next_line_idx = (ibuf->top_line + i) % ibuf->num_lines;
    ibuf->line_lens[next_line_idx] = 0;
  }
}

inline void InputBufferEraseToEndOfLine(struct input_buffer *ibuf) {
  // Erase from cursor until end of line
  int line_idx = (ibuf->top_line + ibuf->current_row) % ibuf->num_lines;
  ibuf->line_lens[line_idx] = ibuf->current_offset;
}

inline void InputBufferEraseToStartOfLine(struct input_buffer *ibuf) {
  // Erase from cursor until beginning of line
  int line_idx = (ibuf->top_line + ibuf->current_row) % ibuf->num_lines;
  ibuf->line_lens[line_idx] -= ibuf->current_offset;
  ibuf->lines[line_idx] = ibuf->current_offset;
}

inline void InputBufferEraseLine(struct input_buffer *ibuf) {
  // Erase entire line
  int line_idx = (ibuf->top_line + ibuf->current_row) % ibuf->num_lines;
  ibuf->line_lens[line_idx] = 0;
}
