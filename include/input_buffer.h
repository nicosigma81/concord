#ifndef INPUT_BUFFER_H
#define INPUT_BUFFER_H

#include <stdint.h>
#include <stdlib.h>

struct data_buffer {
  uint32_t read_idx;
  uint32_t write_idx;
  size_t size;
  char *buf;
};

void data_buffer_init(struct data_buffer *dbuf, const size_t size);
void data_buffer_free(struct data_buffer *dbuf);

int data_buffer_peek(struct data_buffer *dbuf, int32_t idx, char *ch);
int data_buffer_get(struct data_buffer *dbuf, char *ch);
int data_buffer_put(struct data_buffer *dbuf, const char ch);

struct input_buffer {
  int crow;
  int ccol;

  int nrows;
  int ncols;
  int top_row;

  size_t sbuf_size;
  uint32_t *sbuf;
};

/* ----- Initialization / Teardown ----- */
void input_buf_init(struct input_buffer *ibuf, const int ncols,
                    const int nrows);
void input_buf_free(struct input_buffer *ibuf);

/* ----- I/O ----- */
void input_buffer_push_codepoint(struct input_buffer *ibuf, uint32_t codepoint);
uint32_t input_buf_at(struct input_buffer *ibuf, int row, int col);

/* ----- Actions ----- */
// Cursor
void input_buffer_set_cursor_pos(struct input_buffer *ibuf, int row, int col);
void input_buffer_move_cursor_back(struct input_buffer *ibuf);
void input_buffer_next_tab(struct input_buffer *ibuf);

void input_buffer_return_carridge(struct input_buffer *ibuf);
void input_buffer_linefeed(struct input_buffer *ibuf);
void input_buffer_form_feed(struct input_buffer *ibuf);

// Erasing
void input_buffer_clear(struct input_buffer *ibuf);
void input_buffer_erase_to_end(struct input_buffer *ibuf);
void input_buffer_erase_to_beginning(struct input_buffer *ibuf);
void input_buffer_erase_to_end_of_line(struct input_buffer *ibuf);
void input_buffer_erase_to_start_of_line(struct input_buffer *ibuf);
void input_buffer_erase_line(struct input_buffer *ibuf);

#endif
