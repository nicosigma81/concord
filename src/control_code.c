#include <ctype.h>
#include <stdint.h>
#include <unistd.h>

#include "control_code.h"
#include "input_buffer.h"
#include "logging.h"

// TODO: Check validity of / remove these hard-coded limits later
#define MAX_PARAM_NUM 200
#define MAX_INTERMEDIATE_LEN 100

#define GET_BYTE_COLUMN(_byte) ((0xff & _byte) >> 4)
#define C1_CODE_FROM_ESC_FINAL_BYTE(_fbyte) (0xc0 ^ _fbyte)

inline void control_code_free(struct control_code *cc) {
  if (cc->esc.type == ESC_C1_CONTROL && cc->esc.fe_type == C1_CONTROL_CSI) {
    control_sequence_free(&cc->cs);
  }
}

inline void control_sequence_init(struct control_sequence *cs) {
  cs->params = malloc(MAX_PARAM_NUM * sizeof(double));
  if (cs->params == NULL) {
    LOG_ERR("Cannot allocate space for control sequence params.");
    abort();
  }

  cs->pparams = malloc(MAX_PARAM_NUM);
  if (cs->pparams == NULL) {
    LOG_ERR("Cannot allocate space for control sequence params.");
    abort();
  }
}

inline void control_sequence_free(struct control_sequence *cs) {
  free(cs->params);
  free(cs->pparams);
}

inline int parse_escape_sequence(struct escape_sequence *seq, const char *buf,
                                 const size_t bufsize) {
  // Assuming byte immediately previous to buf[0] is ESC, parse the escape
  // sequence into relevant components. Returns the index of the next byte
  // after the final byte of the escape sequence, relative to the starting
  // position

  size_t num_inter = 0;
  char inter[MAX_INTERMEDIATE_LEN];
  for (int idx = 0; idx < bufsize; idx++) {
    int byte_column = GET_BYTE_COLUMN(buf[idx]);
    if (byte_column == 2) {
      inter[num_inter++] = buf[idx];
    } else if (3 <= byte_column && byte_column <= 7) {
      seq->final_byte = buf[idx];
      if (byte_column == 3) {
        seq->type = ESC_PRIVATE_CONTROL;
      } else if (4 <= byte_column && byte_column < 6) {
        seq->type = ESC_C1_CONTROL;
      } else {
        seq->type = ESC_FS_CONTROL;
      }
      seq->numeric_type = 0x0f & inter[0];
      seq->fe_type = C1_CODE_FROM_ESC_FINAL_BYTE(seq->final_byte);
      seq->fs_type = seq->final_byte;
      return idx + 1;
    } else {
      break;
    }
  }
  return -1;
}

int parse_control_sequence(struct control_sequence *cs, const char *buf,
                           const size_t bufsize) {

  // Assuming the character immediately previous to buf[0] is CSI, parse the
  // control sequence into relevant components. Returns the index of the next
  // byte after the final byte of the control sequence, relative to the starting
  // position

  cs->num_params = 0;
  cs->num_pparams = 0;

  // Parse parameter string sequence
  int idx = 0;
  double accum = 0;
  double int_part = 0;
  int is_frac_part = 0;
  while (idx < bufsize) {
    if (GET_BYTE_COLUMN(buf[idx]) != 3) {
      break;
    }

    if (cs->num_params > MAX_PARAM_NUM || cs->num_pparams > MAX_PARAM_NUM) {
      LOG_ERR("Could not parse control sequence. Exceeded maximum parameter "
              "list size.");
      break;
    }

    if (isdigit(buf[idx])) {
      int digit = (buf[idx] - '0');
      if (!is_frac_part) {
        accum = 10 * accum + digit;
      } else {
        accum = (accum + digit) / 10;
      }
    } else if (buf[idx] == ',') {
      is_frac_part = 1;
      int_part = accum;
      accum = 0;
    } else if (buf[idx] == ';') {
      cs->params[cs->num_params++] = int_part + accum;
    } else {
      cs->pparams[cs->num_pparams++] = buf[idx];
    }
    idx++;
  }

  // NOTE: If the next byte is an intermediate byte, we don't handle it (for
  // now).
  int has_intermed_byte = 0;
  int byte_column = GET_BYTE_COLUMN(buf[idx]);
  if (byte_column == 2) {
    has_intermed_byte = 1;
    LOG_WARN("Control sequences with intermediate bytes are not supported.");
  }

  if (byte_column < 2 || byte_column > 7) {
    LOG_ERR("Invalid control sequence.");
    return -1;
  }
  cs->final_byte = buf[idx];

  // This is true temporarily, since we are ignoring intermediate bytes.
  cs->type = CONTROL_SEQUENCE_UNRECOGNIZED;
  if (!has_intermed_byte && cs->num_pparams == 0) {
    cs->type = cs->final_byte;
  } else {
    LOG_WARN("Control sequence with private parameter discarded.");
  }

  return idx + 1;
}

int parse_control_code(struct control_code *cc, const char *buf,
                       const size_t bufsize) {

  int idx = 0;
  cc->c0_code = buf[idx++];

  if (cc->c0_code < C0_CONTROL_NULL || cc->c0_code > C0_CONTROL_IS1) {
    LOG_ERR("Invalid control code.");
    return -1;
  }

  if (cc->c0_code == C0_CONTROL_ESC) {

    int seq_len = parse_escape_sequence(&cc->esc, &buf[idx], bufsize - idx);
    if (seq_len == -1) {
      LOG_ERR("Invalid escape sequence.");
      return -1;
    }
    idx += seq_len;

    if (cc->esc.type == ESC_C1_CONTROL && cc->esc.fe_type == C1_CONTROL_CSI) {

      control_sequence_init(&cc->cs);
      seq_len = parse_control_sequence(&cc->cs, &buf[idx], bufsize - idx);
      if (seq_len == -1) {
        LOG_ERR("Invalid control sequence.");
        return -1;
      }
      idx += seq_len;

    } else {

      LOG_WARN("Non-CSI escape sequences currently unhandled.");
      return -1;
    }
  }

  return idx;
}

void handle_control_sequence(struct input_buffer *ibuf,
                             const struct control_sequence *cs) {

  int new_row = ibuf->crow;
  int new_col = ibuf->ccol;

  switch (cs->type) {
  case CONTROL_SEQUENCE_CCU:
    if (cs->num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    new_row = ibuf->crow - cs->params[0];
    input_buffer_set_cursor_pos(ibuf, new_row, new_col);
    break;
  case CONTROL_SEQUENCE_CUD:
    if (cs->num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    new_row = ibuf->crow + cs->params[0];
    input_buffer_set_cursor_pos(ibuf, new_row, new_col);
    break;
  case CONTROL_SEQUENCE_CUF:
    if (cs->num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    new_col = ibuf->ccol - cs->params[0];
    input_buffer_set_cursor_pos(ibuf, new_row, new_col);
    break;
  case CONTROL_SEQUENCE_CUB:
    if (cs->num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    new_col = ibuf->ccol - cs->params[0];
    input_buffer_set_cursor_pos(ibuf, new_row, new_col);
    break;
  case CONTROL_SEQUENCE_CNL:
    if (cs->num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    new_row = ibuf->crow + cs->params[0] + 1;
    input_buffer_set_cursor_pos(ibuf, new_row, 0);
    break;
  case CONTROL_SEQUENCE_CPL:
    if (cs->num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    new_row = ibuf->crow - cs->params[0] - 1;
    input_buffer_set_cursor_pos(ibuf, new_row, 0);
    break;
  case CONTROL_SEQUENCE_CHA:
    if (cs->num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    input_buffer_set_cursor_pos(ibuf, new_row, cs->params[0]);
    break;
  case CONTROL_SEQUENCE_HVP:
  case CONTROL_SEQUENCE_CUP:
    if (cs->num_params == 0 && cs->type == CONTROL_SEQUENCE_HVP) {
      LOG_ERR("Unrecognized escape sequence '\\ef'.");
      break;
    }
    input_buffer_set_cursor_pos(ibuf, 0, 0);
    if (cs->num_params == 2) {
      input_buffer_set_cursor_pos(ibuf, cs->params[0], cs->params[1]);
    } else {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
  case CONTROL_SEQUENCE_DSR:
    LOG_ERR("'CONTROL_SEQUENCE_DSR' Not implemented.");
    break;
  case CONTROL_SEQUENCE_DL:
    LOG_ERR("'CONTROL_SEQUENCE_DL' Not implemented.");
    break;
  case CONTROL_SEQUENCE_ED:
    if (cs->num_params != 0 && cs->num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    if (cs->num_params == 0 || (cs->num_params == 1 && cs->params[0] == 0)) {
      // Erase from cursor until end of screen
      input_buffer_erase_to_end(ibuf);
      break;
    }
    if (cs->params[0] == 1) {
      // Erase from cursor until beginning of screen
      input_buffer_erase_to_beginning(ibuf);
      break;
    }
    if (cs->params[0] == 2) {
      // Erase entire screen
      input_buffer_clear_screen(ibuf);
      break;
    }
    if (cs->params[0] == 3) {
      // Erase saved lines
      LOG_ERR("Erasing saved lines not implemented.");
      break;
    }
    break;
  case CONTROL_SEQUENCE_EL:
    if (cs->num_params != 0 && cs->num_params != 1) {
      LOG_ERR("Unrecognized escape sequence.");
      break;
    }
    if (cs->num_params == 0 || (cs->num_params == 1 && cs->params[0] == 0)) {
      // Erase from cursor until end of line
      input_buffer_erase_to_end_of_line(ibuf);
      break;
    }
    if (cs->params[0] == 1) {
      // Erase from cursor until beginning of line
      input_buffer_erase_to_start_of_line(ibuf);
      break;
    }
    if (cs->params[0] == 2) {
      // Erase entire line
      input_buffer_erase_line(ibuf);
      break;
    }
    break;
  case CONTROL_SEQUENCE_SGR:
    LOG_ERR("'CONTROL_SEQUENCE_SGR' Not implemented.");
    break;
  case CONTROL_SEQUENCE_SM:
    LOG_ERR("'CONTROL_SEQUENCE_SM' Not implemented.");
    break;
  case CONTROL_SEQUENCE_RM:
    LOG_ERR("'CONTROL_SEQUENCE_RM' Not implemented.");
    break;
  case CONTROL_SEQUENCE_SCP:
    LOG_ERR("'CONTROL_SEQUENCE_SCP' Not implemented.");
    break;
  case CONTROL_SEQUENCE_RCP:
    LOG_ERR("'CONTROL_SEQUENCE_RCP' Not implemented.");
    break;
  default:
  case CONTROL_SEQUENCE_UNRECOGNIZED:
    LOG_ERR("Control sequence unrecognized.");
    break;
  }
}

void handle_control_code(struct input_buffer *ibuf, struct control_code *cc) {

  // NOTE: This handles the control codes whose behavior is specified by the
  // Unicode standard, for future compatability. All are C0 control codes
  // except NEL, which is an 8-bit C1 control code.

  // NOTE: Characters NEL, LF, CR, and the combination CRLF, can all be
  // interpreted as a "newline function" (NLF), and which denotes this funciton
  // depends on the platform. For now, LF advance the cursor one line down, and
  // CR sets the cursor to column 0. NEL does both (i.e. same as CRLF).

  // FIXME (VERY IMPORTANT): Need to pass in buffer size to this function and
  // all that it calls, otherwise we risk overrunning the buffer upon recieving
  // a malformed control code.

#if 0
  if (buf[0] == C1_CONTROL_NEL) {
    input_buffer_return_carridge(ibuf);
    input_buffer_linefeed(ibuf);
  }
#endif

  switch (cc->c0_code) {
  case C0_CONTROL_BEL:
    LOG_ERR("Bell not implemented.");
  case C0_CONTROL_BS:
    input_buffer_move_cursor_back(ibuf);
    break;
  case C0_CONTROL_HT:
    LOG_ERR("Tab not implemented.");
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
    if (cc->esc.type == ESC_C1_CONTROL && cc->esc.fe_type == C1_CONTROL_CSI) {
      handle_control_sequence(ibuf, &cc->cs);
    }
    break;
  default:
    LOG_MESSAGE(LOG_ERROR, "Control code ^%c not handled.",
                C0_CARET_NOTATION(cc->c0_code));
    break;
  }
}
