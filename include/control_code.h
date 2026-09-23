#ifndef CONTROL_CODE_H
#define CONTROL_CODE_H

#include "input_buffer.h"

#define C0_CARET_NOTATION(_code) (0x40 ^ (_code))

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

typedef enum {
  ESC_SAVE_POS_DEC = 0x37,
  ESC_RESTORE_POS_DEC = 0x38,
} FpControlType_t;

typedef enum {
  ESC_FS_DMI = 0x60,
  ESC_FS_INT = 0x61,
  ESC_FS_EMI = 0x62,
  ESC_FS_RIS = 0x63,
  ESC_FS_CMD = 0x64,
  ESC_FS_LS2 = 0x6e,
  ESC_FS_LS3 = 0x6f,
  ESC_FS_LS3R = 0x7c,
  ESC_FS_LS2R = 0x7d,
  ESC_FS_LS1R = 0x7e,
} FsControlType_t;

typedef enum {
  ESC_NUMERIC_TYPE,
  ESC_PRIVATE_CONTROL,
  ESC_C1_CONTROL,
  ESC_FS_CONTROL,
} ESCSequenceType_t;

struct escape_sequence {
  char final_byte;
  uint8_t numeric_type;
  FpControlType_t fp_type;
  C1ControlCode_t fe_type;
  FsControlType_t fs_type;
  ESCSequenceType_t type;
};

// NOTE: This enum has value equal to the final byte of the control sequence,
// which identifies its control function together with a potential intermediate
// byte.
typedef enum {
  CONTROL_SEQUENCE_CCU = 'A', // Standardized
  CONTROL_SEQUENCE_CUD = 'B',
  CONTROL_SEQUENCE_CUF = 'C',
  CONTROL_SEQUENCE_CUB = 'D',
  CONTROL_SEQUENCE_CNL = 'E',
  CONTROL_SEQUENCE_CPL = 'F',
  CONTROL_SEQUENCE_CHA = 'G',
  CONTROL_SEQUENCE_CUP = 'H',
  CONTROL_SEQUENCE_ED = 'J',
  CONTROL_SEQUENCE_EL = 'K',
  CONTROL_SEQUENCE_DL = 'M',
  CONTROL_SEQUENCE_HVP = 'f',
  CONTROL_SEQUENCE_SM = 'h',
  CONTROL_SEQUENCE_RM = 'l',
  CONTROL_SEQUENCE_SGR = 'm',
  CONTROL_SEQUENCE_DSR = 'n',
  CONTROL_SEQUENCE_SCP = 's',
  CONTROL_SEQUENCE_RCP = 'u',
  CONTROL_SEQUENCE_UNRECOGNIZED = -1,
} ControlSequenceType_t;

struct control_sequence {
  uint32_t num_params;
  double *params;
  uint32_t num_pparams;
  char *pparams;
  char final_byte;
  ControlSequenceType_t type;
};

struct control_code {
  C0ControlCode_t c0_code;
  struct escape_sequence esc;
  struct control_sequence cs;
};

void ControlSequenceInit(struct control_sequence *cs, memory_arena_t *mem);
void ControlSequenceFree(memory_arena_t *mem);
void ControlCodeFree(struct control_code *cc, memory_arena_t *mem);

int ParseEscapeSequence(struct escape_sequence *seq, const char *buf,
                        const size_t bufsize);

int ParseControlSequence(struct control_sequence *cs, const char *buf,
                         const size_t bufsize);

int ParseControlCode(struct control_code *cc, const char *buf,
                     const size_t bufsize, memory_arena_t *mem);

void HandleControlSequence(struct input_buffer *ibuf,
                           const struct control_sequence *cs);

void HandleControlCode(struct input_buffer *ibuf, struct control_code *cc);

#endif
