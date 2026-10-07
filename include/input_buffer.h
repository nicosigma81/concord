#ifndef INPUT_BUFFER_H
#define INPUT_BUFFER_H

#include <stdint.h>
#include <stdlib.h>

#include "util.h"

struct input_buffer {
  int current_row;
  int current_offset;

  int nrows;
  int ncols;

  int num_lines;
  int top_line;
  int last_line;

  uint32_t *line_lens;
  uint32_t *lines;

  uint32_t write_pos;
  size_t sbuf_len;
  size_t sbuf_size;
  uint8_t *sbuf;
};

/* ----- Initialization / Teardown ----- */
// TODO: Make the input buffer a memory mapped circular buffer
void InputBufferInit(struct input_buffer *ibuf, const int ncols,
                     const int nrows, memory_arena_t *mem);
void InputBufferFree(struct input_buffer *ibuf, memory_arena_t *mem);
void InputBufferResize(struct input_buffer *ibuf, int nrows, int ncols);

/* ----- I/O ----- */
void InputBufferPushByte(struct input_buffer *ibuf, uint8_t byte);
uint8_t InputBufferGetAt(struct input_buffer *ibuf, int row, int col);

/* ----- Actions ----- */
// Cursor
void InputBufferSetCursorPos(struct input_buffer *ibuf, int row, int col);
void InputBufferMoveCursorBack(struct input_buffer *ibuf);
void InputBufferNextTab(struct input_buffer *ibuf);

void InputBufferReturnCarridge(struct input_buffer *ibuf);
void InputBufferLineFeed(struct input_buffer *ibuf);
void InputBufferFormFeed(struct input_buffer *ibuf);

// Erasing
// FIXME: These functions should be handled by the renderer
void InputBufferClearScreen(struct input_buffer *ibuf);
void InputBufferEraseToEnd(struct input_buffer *ibuf);
void InputBufferEraseToBeginning(struct input_buffer *ibuf);
void InputBufferEraseToEndOfLine(struct input_buffer *ibuf);
void InputBufferEraseToStartOfLine(struct input_buffer *ibuf);
void InputBufferEraseLine(struct input_buffer *ibuf);

#endif
