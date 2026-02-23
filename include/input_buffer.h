#ifndef INPUT_BUFFER_H
#define INPUT_BUFFER_H

#include <stdint.h>

void input_buf_init(const int ncols, const int nrows);
void input_buf_free();

int input_buf_read_bytes(int fd);
void input_buf_push_codepoint(uint32_t codepoint);
uint32_t input_buf_at(int row, int col);

#endif
