#include <ctype.h>
#include <unistd.h>

#include "control_code.h"
#include "input_buffer.h"
#include "logging.h"

// TODO: Check validity of / remove these hard-coded limits later
#define MAX_PARAM_STRING_NUM 100
#define MAX_INTERMEDIATE_SIZE 200

#define C0_CARET_NOTATION(_code) (0x40 ^ _code)

typedef enum {
  C0_CONTROL_NULL = '\0',
  C0_CONTROL_SOH = '\x01',
  C0_CONTROL_STX = '\x02',
  C0_CONTROL_ETX = '\x03',
  C0_CONTROL_EOT = '\x04',
  C0_CONTROL_ENQ = '\x05',
  C0_CONTROL_ACK = '\x06',
  C0_CONTROL_BEL = '\a',
  C0_CONTROL_BS = '\b',
  C0_CONTROL_HT = '\t',
  C0_CONTROL_LF = '\n',
  C0_CONTROL_VT = '\v',
  C0_CONTROL_FF = '\f',
  C0_CONTROL_CR = '\r',
  C0_CONTROL_SO = '\x0e',
  C0_CONTROL_SI = '\x0f',
  C0_CONTROL_DLE = '\x10',
  C0_CONTROL_DC1 = '\x11',
  C0_CONTROL_DC2 = '\x12',
  C0_CONTROL_DC3 = '\x13',
  C0_CONTROL_DC4 = '\x14',
  C0_CONTROL_NAK = '\x15',
  C0_CONTROL_SYN = '\x16',
  C0_CONTROL_ETB = '\x17',
  C0_CONTROL_CAN = '\x18',
  C0_CONTROL_EM = '\x19',
  C0_CONTROL_SUB = '\x1a',
  C0_CONTROL_ESC = '\x1b',
  C0_CONTROL_IS4 = '\x1c',
  C0_CONTROL_IS3 = '\x1d',
  C0_CONTROL_IS2 = '\x1e',
  C0_CONTROL_IS1 = '\x1f',
} C0ControlCode_t;

// NOTE: These represent the single-byte 8-bit encodings for the C1 control
// codes. The 7-bit escaped invocations would be handled separately by the
// functions that parse escape sequences.
typedef enum {
  C1_CONTROL_BPH = 0x82,
  C1_CONTROL_NBH = 0x83,
  C1_CONTROL_NEL = 0x85,
  C1_CONTROL_SSA = 0x86,
  C1_CONTROL_ESA = 0x87,
  C1_CONTROL_HTS = 0x88,
  C1_CONTROL_HTJ = 0x89,
  C1_CONTROL_VTS = 0x8a,
  C1_CONTROL_PLD = 0x8b,
  C1_CONTROL_PLU = 0x8c,
  C1_CONTROL_RI = 0x8d,
  C1_CONTROL_SS2 = 0x8e,
  C1_CONTROL_SS3 = 0x8f,
  C1_CONTROL_DCS = 0x90,
  C1_CONTROL_PU1 = 0x91,
  C1_CONTROL_PU2 = 0x92,
  C1_CONTROL_STS = 0x93,
  C1_CONTROL_CCH = 0x94,
  C1_CONTROL_MW = 0x95,
  C1_CONTROL_SPA = 0x96,
  C1_CONTROL_EPA = 0x97,
  C1_CONTROL_SOS = 0x98,
  C1_CONTROL_SCI = 0x9a,
  C1_CONTROL_CSI = 0x9b,
  C1_CONTROL_ST = 0x9c,
  C1_CONTROL_OSC = 0x9d,
  C1_CONTROL_PM = 0x9e,
  C1_CONTROL_APC = 0x9f,
} C1ControlCode_t;

// NOTE: This enum has value equal to the final byte of the escape sequence,
// which identifies its control function.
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

#if 0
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
#endif

static inline void parse_param_string(char *buf, int *idx_p, int vals[],
                                      int *num) {
  // FIXME: This is not a complete implementation (cannot handle 0x3a
  // separator chars).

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

void control_sequence_perform_function(struct input_buffer *ibuf, char *linebuf,
                                       int *byte_idx_p) {

  if (linebuf[(*byte_idx_p)++] != '[') {
    LOG_ERR("Not a valid control sequence.");
    return;
  }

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

int escape_code_perform_function(struct input_buffer *ibuf, char *linebuf,
                                 int *byte_idx_p) {

  if (linebuf[(*byte_idx_p)++] != C0_CONTROL_ESC) {
    return -1;
  }
  control_sequence_perform_function(ibuf, linebuf, byte_idx_p);

  return 0;
}

inline void handle_control_code(struct input_buffer *ibuf, char *linebuf,
                                int *byte_idx_p) {

  // NOTE: This handles the control codes whose behavior is specified by the
  // Unicode standard, for future compatability. All are C0 control codes
  // except NEL, which is an 8-bit C1 control code.

  // NOTE: Characters NEL, LF, CR, and the combination CRLF, can all be
  // interpreted as a "newline function" (NLF), and which denotes this funciton
  // depends on the platform. For now, LF advance the cursor one line down, and
  // CR sets the cursor to column 0. NEL does both (i.e. same as CRLF).

  int ch = linebuf[*byte_idx_p];
  if (ch == C1_CONTROL_NEL) {
    input_buffer_return_carridge(ibuf);
    input_buffer_linefeed(ibuf);
  }

  C0ControlCode_t code = ch;
  switch (code) {
  case C0_CONTROL_BEL:
    LOG_ERR("Bell not implemented.");
  case C0_CONTROL_BS:
    input_buffer_move_cursor_back(ibuf);
    break;
  case C0_CONTROL_HT:
    input_buffer_next_tab(ibuf);
    break;
  case C0_CONTROL_LF:
    input_buffer_linefeed(ibuf);
    break;
  case C0_CONTROL_VT:
    LOG_ERR("Vertical tab not implemented.");
    break;
  case C0_CONTROL_FF:
    input_buffer_form_feed(ibuf);
    break;
  case C0_CONTROL_CR:
    input_buffer_return_carridge(ibuf);
    break;
  case C0_CONTROL_ESC:
    escape_code_perform_function(ibuf, linebuf, byte_idx_p);
    break;
  default:
    LOG_MESSAGE(LOG_ERROR, "Control code ^%c not handled.",
                C0_CARET_NOTATION(code));
    break;
  }
}
