#ifndef INPUT_BUFFER_H
#define INPUT_BUFFER_H

#include <stdint.h>
#include <stdlib.h>

struct input_buffer {
  int crow;
  int ccol;

  int nrows;
  int ncols;
  int top_row;

  size_t sbuf_size;
  uint32_t *sbuf;
};

void input_buf_init(struct input_buffer *ibuf, const int ncols,
                    const int nrows);
void input_buf_free(struct input_buffer *ibuf);

int input_buf_read_bytes(struct input_buffer *ibuf, int fd);
void input_buf_push_codepoint(struct input_buffer *ibuf, uint32_t codepoint);
uint32_t input_buf_at(struct input_buffer *ibuf, int row, int col);

#endif
