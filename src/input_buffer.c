#include <ctype.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include "input_buffer.h"
#include "logging.h"
#include "util.h"

#define TAB_WIDTH 4
#define MAX_PARAM_STRING_NUM 100

typedef enum {
  ASCII_BEL = '\a',
  ASCII_BS = '\b',
  ASCII_HT = '\t',
  ASCII_LF = '\n',
  ASCII_VT = '\v',
  ASCII_FF = '\f',
  ASCII_CR = '\r',
  ASCII_ESC = '\033',
  ASCII_DEL = '\177'
} ASCIICode_t;

typedef enum {
  ESC_CURSOR_UP_N = 'A',
  ESC_CURSOR_DOWN_N = 'B',
  ESC_CURSOR_RIGHT_N = 'C',
  ESC_CURSOR_LEFT_N = 'D',
  ESC_CURSOR_NEXT_N_DOWN = 'E',
  ESC_CURSOR_PREV_N_UP = 'F',
  ESC_CURSOR_TO_COL_N = 'G',
  ESC_CURSOR_HOME_OR_LOC = 'H',
  ESC_CURSOR_TO_LOC = 'f',
  ESC_CURSOR_REQUEST_POS = 'n',
  ESC_CURSOR_UP_ONE_SCROLL = 'M',
  ESC_CURSOR_SAVE_POS_DEC = '7',
  ESC_CURSOR_RESTORE_POS_DEC = '8',
  ESC_CURSOR_SAVE_POS_SCO = 's',
  ESC_CURSOR_RESTORE_POS_SCO = 'u',
  ESC_ERASE_IN_SCREEN = 'J',
  ESC_ERASE_IN_LINE = 'K',
  ESC_COLOR_GRAPHICS = 'm',
  ESC_SET_MODE = 'h',
  ESC_RESET_MODE = 'l',
} EscapeCodeEndChar_t;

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

static inline int get_idx(struct input_buffer *ibuf, int row, int col) {
  int stride = ibuf->ncols + 1;
  return col + stride * ((row + ibuf->top_row) % ibuf->nrows);
}

inline uint32_t input_buf_at(struct input_buffer *ibuf, int row, int col) {
  return ibuf->sbuf[get_idx(ibuf, row, col)];
}

static inline void ascii_code_del(struct input_buffer *ibuf) {
  if (ibuf->ccol > 0) {
    ibuf->sbuf[ibuf->ccol--] = '\0';
  }
  return;
}

static inline void ascii_code_backspace(struct input_buffer *ibuf) {
  if (ibuf->ccol > 0) {
    ibuf->ccol--;
  }
}

static inline void ascii_code_horizontal_tab(struct input_buffer *ibuf) {
  int next_stop = (ibuf->ccol + TAB_WIDTH) / TAB_WIDTH;
  if (next_stop < ibuf->ncols) {
    ibuf->ccol = next_stop;
  }
}

static inline void ascii_code_return(struct input_buffer *ibuf) {
  ibuf->ccol = 0;
}

static inline void ascii_code_linefeed(struct input_buffer *ibuf) {
  if (ibuf->crow < ibuf->nrows - 1) {
    ibuf->crow++;
  } else {
    // Clear next row for use, since this is a circular buffer
    if (ibuf->crow == ibuf->nrows - 1) {
      memset(&ibuf->sbuf[get_idx(ibuf, ibuf->crow + 1, 0)], 0, ibuf->ncols);
    }
    ibuf->top_row = (ibuf->top_row + 1) % ibuf->nrows;
  }
}

static inline void ascii_code_formfeed(struct input_buffer *ibuf) {
  ibuf->top_row = 0;
  _clear_buf(ibuf);
}

static inline void parse_param_string(char *buf, int *idx_p, int vals[],
                                      int *num) {
  *num = 0;
  int should_stop = 0;
  while (!should_stop) {
    if (isdigit(buf[*idx_p])) {
      vals[*num] = 10 * vals[*num] + (buf[*idx_p] - '0');
      (*idx_p)++;
    } else if (buf[*idx_p] == ';') {
      vals[++(*num)] = 0;
    } else {
      should_stop = 1;
    }
  }
}

static inline void set_cursor_pos(struct input_buffer *ibuf, int row, int col) {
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

static inline void ascii_code_escape(struct input_buffer *ibuf, char *linebuf,
                                     int *byte_idx_p) {

  if (linebuf[++(*byte_idx_p)] != '[') {
    LOG_MESSAGE(LOG_ERROR,
                "Unrecognized escape sequence beginning with '%c'.\n",
                linebuf[*byte_idx_p]);
    return;
  }
  (*byte_idx_p)++;

  int num_params = 0;
  int param_vals[MAX_PARAM_STRING_NUM];
  parse_param_string(linebuf, byte_idx_p, param_vals, &num_params);

  int new_row = ibuf->crow;
  int new_col = ibuf->ccol;

  EscapeCodeEndChar_t endch = linebuf[*byte_idx_p];
  switch (endch) {
  case ESC_CURSOR_UP_N:
    if (num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.\n");
      break;
    }
    new_row = ibuf->crow - param_vals[0];
    set_cursor_pos(ibuf, new_row, new_col);
    break;
  case ESC_CURSOR_DOWN_N:
    if (num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.\n");
      break;
    }
    new_row = ibuf->crow + param_vals[0];
    set_cursor_pos(ibuf, new_row, new_col);
    break;
  case ESC_CURSOR_RIGHT_N:
    if (num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.\n");
      break;
    }
    new_col = ibuf->ccol - param_vals[0];
    set_cursor_pos(ibuf, new_row, new_col);
    break;
  case ESC_CURSOR_LEFT_N:
    if (num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.\n");
      break;
    }
    new_col = ibuf->ccol - param_vals[0];
    set_cursor_pos(ibuf, new_row, new_col);
    break;
  case ESC_CURSOR_NEXT_N_DOWN:
    if (num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.\n");
      break;
    }
    new_row = ibuf->crow + param_vals[0] + 1;
    set_cursor_pos(ibuf, new_row, 0);
    break;
  case ESC_CURSOR_PREV_N_UP:
    if (num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.\n");
      break;
    }
    new_row = ibuf->crow - param_vals[0] - 1;
    set_cursor_pos(ibuf, new_row, 0);
    break;
  case ESC_CURSOR_TO_COL_N:
    if (num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.\n");
      break;
    }
    set_cursor_pos(ibuf, new_row, param_vals[0]);
    break;
  case ESC_CURSOR_TO_LOC:
  case ESC_CURSOR_HOME_OR_LOC:
    if (num_params == 0 && linebuf[*byte_idx_p] == ESC_CURSOR_TO_LOC) {
      LOG_ERR("Unrecognized escape sequence '\\ef'.\n");
      break;
    }
    set_cursor_pos(ibuf, 0, 0);
    if (num_params == 2) {
      set_cursor_pos(ibuf, param_vals[0], param_vals[1]);
    } else {
      LOG_ERR("Unrecognized escape sequence.\n");
      break;
    }
  case ESC_CURSOR_REQUEST_POS:
    LOG_ERR("'ESC_CURSOR_REQUEST_POS' Not implemented.\n");
    break;
  case ESC_CURSOR_UP_ONE_SCROLL:
    LOG_ERR("'ESC_CURSOR_UP_ONE_SCROLL' Not implemented.\n");
    break;
  case ESC_CURSOR_SAVE_POS_DEC:
    LOG_ERR("'ESC_CURSOR_SAVE_POS_DEC' Not implemented.\n");
    break;
  case ESC_CURSOR_RESTORE_POS_DEC:
    LOG_ERR("'ESC_CURSOR_RESTORE_POS_DEC' Not implemented.\n");
    break;
  case ESC_CURSOR_SAVE_POS_SCO:
    LOG_ERR("'ESC_CURSOR_SAVE_POS_SCO' Not implemented.\n");
    break;
  case ESC_CURSOR_RESTORE_POS_SCO:
    LOG_ERR("'ESC_CURSOR_RESTORE_POS_SCO' Not implemented.\n");
    break;
  case ESC_ERASE_IN_SCREEN:
    if (num_params != 0 && num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.\n");
      break;
    }
    if (num_params == 0 || (num_params == 1 && param_vals[0] == 0)) {
      // Erase from cursor until end of screen
      size_t buf_idx = get_idx(ibuf, ibuf->crow, ibuf->ccol);
      memset(&ibuf->sbuf[buf_idx], 0, ibuf->sbuf_size - buf_idx);
      break;
    }
    if (param_vals[0] == 1) {
      // Erase from cursor until beginning of screen
      size_t buf_idx = get_idx(ibuf, ibuf->crow, ibuf->ccol);
      memset(ibuf->sbuf, 0, buf_idx);
      break;
    }
    if (param_vals[0] == 2) {
      // Erase entire screen
      memset(ibuf->sbuf, 0, ibuf->sbuf_size);
      break;
    }
    if (param_vals[0] == 3) {
      // Erase saved lines
      LOG_ERR("Erasing saved lines not implemented.\n");
      break;
    }
    break;
  case ESC_ERASE_IN_LINE:
    if (num_params != 0 && num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.\n");
      break;
    }

    size_t cur_idx = get_idx(ibuf, ibuf->crow, ibuf->ccol);
    if (num_params == 0 || (num_params == 1 && param_vals[0] == 0)) {
      // Erase from cursor until end of line
      size_t endl_idx = get_idx(ibuf, ibuf->crow, ibuf->ncols - 1);
      memset(&ibuf->sbuf[cur_idx], 0, endl_idx - cur_idx);
      break;
    }
    if (param_vals[0] == 1) {
      // Erase from cursor until beginning of line
      size_t startl_idx = get_idx(ibuf, ibuf->crow, 0);
      memset(&ibuf->sbuf[cur_idx], 0, cur_idx - startl_idx);
      break;
    }
    if (param_vals[0] == 2) {
      // Erase entire line
      size_t startl_idx = get_idx(ibuf, ibuf->crow, 0);
      memset(&ibuf->sbuf[startl_idx], 0, ibuf->ncols);
      break;
    }

    break;
  case ESC_COLOR_GRAPHICS:
    LOG_ERR("'ESC_COLOR_GRAPHICS' Not implemented.\n");
    break;
  case ESC_SET_MODE:
    LOG_ERR("'ESC_SET_MODE' Not implemented.\n");
    break;
  case ESC_RESET_MODE:
    LOG_ERR("'ESC_RESET_MODE' Not implemented.\n");
    break;
  }
}

static inline void handle_control_code(struct input_buffer *ibuf, char *linebuf,
                                       int *byte_idx_p) {

  ASCIICode_t code = linebuf[*byte_idx_p];
  switch (code) {
  case ASCII_BEL:
    LOG_ERR("Bell not implemented.\n");
  case ASCII_BS:
    ascii_code_backspace(ibuf);
    break;
  case ASCII_HT:
    ascii_code_horizontal_tab(ibuf);
    break;
  case ASCII_VT:
    LOG_ERR("Vertical tab not implemented.\n");
    break;
  case ASCII_LF:
    ascii_code_linefeed(ibuf);
    break;
  case ASCII_FF:
    ascii_code_formfeed(ibuf);
    break;
  case ASCII_CR:
    ascii_code_return(ibuf);
    break;
  case ASCII_ESC:
    ascii_code_escape(ibuf, linebuf, byte_idx_p);
    break;
  case ASCII_DEL:
    ascii_code_del(ibuf);
    break;
  }
}

static inline void input_buf_push_codepoint(struct input_buffer *ibuf,
                                            uint32_t codepoint) {
  int idx = get_idx(ibuf, ibuf->crow, ibuf->ccol);
  ibuf->sbuf[idx] = codepoint;
  LOG_MESSAGE(LOG_DEBUG, "Input buffer: '%c' written at (%d,%d)", codepoint,
              ibuf->ccol, ibuf->crow);

  if (ibuf->ccol < ibuf->ncols - 1) {
    // TODO: Wrap
    ibuf->ccol++;
  }
}

inline int input_buf_read_bytes(struct input_buffer *ibuf, int fd) {

  size_t bufsz = 1024;
  char *linebuf = malloc_chk(bufsz);

  ssize_t bytes_read;
  if ((bytes_read = read(fd, linebuf, bufsz)) <= 0) {
    return -1;
  }

  LOG_MESSAGE(LOG_INFO, "Read %lu bytes.", bytes_read);

  for (int i = 0; i < bytes_read; i++) {
    if (iscntrl(linebuf[i])) {
      handle_control_code(ibuf, linebuf, &i);
    } else if (isprint(linebuf[i])) {
      // FIXME: This is only capable of recieving ASCII characters as input
      // Need to be able to decode unicode in order to fix this
      uint32_t codepoint = linebuf[i];
      input_buf_push_codepoint(ibuf, codepoint);
    }
  }

  return bytes_read;
}
