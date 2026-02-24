#include <ctype.h>
#include <unistd.h>

#include "control_code.h"
#include "input_buffer.h"
#include "logging.h"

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
} EscapeCodeFinalByte_t;

static inline int parse_escape(const char *buf, const size_t bufsize,
                               char *inter, size_t *num_inter, char *final) {
  // Assuming byte immediately previous to buf[0] is ESC, parse the escape
  // sequence into relevant components.

  for (int idx = 0; idx < bufsize; idx++) {
    if ((buf[idx] & (~0x2f)) == 0) {
      inter[(*num_inter)++] = buf[idx];
    } else {
      *final = buf[idx];
      return idx;
    }
  }
  return -1;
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

void escape_code_perform_function(struct input_buffer *ibuf, char *linebuf,
                                  int *byte_idx_p) {

  if (linebuf[++(*byte_idx_p)] != '[') {
    LOG_MESSAGE(LOG_ERROR,
                "Unrecognized escape sequence beginning with '%c'.\n",
                linebuf[*byte_idx_p]);
    return;
  }
  (*byte_idx_p)++;

  int is_screen_mode = 0;
  if (linebuf[*byte_idx_p] == '=') {
    is_screen_mode = 1;
    (*byte_idx_p)++;
  }

  int num_params = 0;
  int param_vals[MAX_PARAM_STRING_NUM];
  parse_param_string(linebuf, byte_idx_p, param_vals, &num_params);

  int new_row = ibuf->crow;
  int new_col = ibuf->ccol;

  EscapeCodeFinalByte_t endch = linebuf[*byte_idx_p];
  switch (endch) {
  case ESC_CURSOR_UP_N:
    if (num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    new_row = ibuf->crow - param_vals[0];
    input_buffer_set_cursor_pos(ibuf, new_row, new_col);
    break;
  case ESC_CURSOR_DOWN_N:
    if (num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    new_row = ibuf->crow + param_vals[0];
    input_buffer_set_cursor_pos(ibuf, new_row, new_col);
    break;
  case ESC_CURSOR_RIGHT_N:
    if (num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    new_col = ibuf->ccol - param_vals[0];
    input_buffer_set_cursor_pos(ibuf, new_row, new_col);
    break;
  case ESC_CURSOR_LEFT_N:
    if (num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    new_col = ibuf->ccol - param_vals[0];
    input_buffer_set_cursor_pos(ibuf, new_row, new_col);
    break;
  case ESC_CURSOR_NEXT_N_DOWN:
    if (num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    new_row = ibuf->crow + param_vals[0] + 1;
    input_buffer_set_cursor_pos(ibuf, new_row, 0);
    break;
  case ESC_CURSOR_PREV_N_UP:
    if (num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    new_row = ibuf->crow - param_vals[0] - 1;
    input_buffer_set_cursor_pos(ibuf, new_row, 0);
    break;
  case ESC_CURSOR_TO_COL_N:
    if (num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    input_buffer_set_cursor_pos(ibuf, new_row, param_vals[0]);
    break;
  case ESC_CURSOR_TO_LOC:
  case ESC_CURSOR_HOME_OR_LOC:
    if (num_params == 0 && linebuf[*byte_idx_p] == ESC_CURSOR_TO_LOC) {
      LOG_ERR("Unrecognized escape sequence '\\ef'.");
      break;
    }
    input_buffer_set_cursor_pos(ibuf, 0, 0);
    if (num_params == 2) {
      input_buffer_set_cursor_pos(ibuf, param_vals[0], param_vals[1]);
    } else {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
  case ESC_CURSOR_REQUEST_POS:
    LOG_ERR("'ESC_CURSOR_REQUEST_POS' Not implemented.");
    break;
  case ESC_CURSOR_UP_ONE_SCROLL:
    LOG_ERR("'ESC_CURSOR_UP_ONE_SCROLL' Not implemented.");
    break;
  case ESC_CURSOR_SAVE_POS_DEC:
    LOG_ERR("'ESC_CURSOR_SAVE_POS_DEC' Not implemented.");
    break;
  case ESC_CURSOR_RESTORE_POS_DEC:
    LOG_ERR("'ESC_CURSOR_RESTORE_POS_DEC' Not implemented.");
    break;
  case ESC_CURSOR_SAVE_POS_SCO:
    LOG_ERR("'ESC_CURSOR_SAVE_POS_SCO' Not implemented.");
    break;
  case ESC_CURSOR_RESTORE_POS_SCO:
    LOG_ERR("'ESC_CURSOR_RESTORE_POS_SCO' Not implemented.");
    break;
  case ESC_ERASE_IN_SCREEN:
    if (num_params != 0 && num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    if (num_params == 0 || (num_params == 1 && param_vals[0] == 0)) {
      // Erase from cursor until end of screen
      input_buffer_erase_to_end(ibuf);
      break;
    }
    if (param_vals[0] == 1) {
      // Erase from cursor until beginning of screen
      input_buffer_erase_to_beginning(ibuf);
      break;
    }
    if (param_vals[0] == 2) {
      // Erase entire screen
      input_buffer_clear(ibuf);
      break;
    }
    if (param_vals[0] == 3) {
      // Erase saved lines
      LOG_ERR("Erasing saved lines not implemented.");
      break;
    }
    break;
  case ESC_ERASE_IN_LINE:
    if (num_params != 0 && num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    if (num_params == 0 || (num_params == 1 && param_vals[0] == 0)) {
      // Erase from cursor until end of line
      input_buffer_erase_to_end_of_line(ibuf);
      break;
    }
    if (param_vals[0] == 1) {
      // Erase from cursor until beginning of line
      input_buffer_erase_to_start_of_line(ibuf);
      break;
    }
    if (param_vals[0] == 2) {
      // Erase entire line
      input_buffer_erase_line(ibuf);
      break;
    }
    break;
  case ESC_COLOR_GRAPHICS:
    LOG_ERR("'ESC_COLOR_GRAPHICS' Not implemented.");
    break;
  case ESC_SET_MODE:
    if (!is_screen_mode) {
      LOG_ERR("Invalid escape sequence.");
    }
    LOG_ERR("'ESC_SET_MODE' Not implemented.");
    break;
  case ESC_RESET_MODE:
    if (!is_screen_mode) {
      LOG_ERR("Invalid escape sequence.");
    }
    LOG_ERR("'ESC_RESET_MODE' Not implemented.");
    break;
  }
}

inline void handle_control_code(struct input_buffer *ibuf, char *linebuf,
                                int *byte_idx_p) {

  ASCIICode_t code = linebuf[*byte_idx_p];
  switch (code) {
  case ASCII_BEL:
    LOG_ERR("Bell not implemented.");
  case ASCII_BS:
    input_buffer_move_cursor_back(ibuf);
    break;
  case ASCII_HT:
    input_buffer_next_tab(ibuf);
    break;
  case ASCII_VT:
    LOG_ERR("Vertical tab not implemented.");
    break;
  case ASCII_LF:
    input_buffer_linefeed(ibuf);
    break;
  case ASCII_FF:
    input_buffer_form_feed(ibuf);
    break;
  case ASCII_CR:
    input_buffer_return_carridge(ibuf);
    break;
  case ASCII_ESC:
    escape_code_perform_function(ibuf, linebuf, byte_idx_p);
    break;
  case ASCII_DEL:
    // Should be ignored
    break;
  }
}
