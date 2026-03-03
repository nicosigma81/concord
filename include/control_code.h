#ifndef CONTROL_CODE_H
#define CONTROL_CODE_H

#include "input_buffer.h"

#define C0_CARET_NOTATION(_code) (0x40 ^ _code)

int handle_control_code(struct input_buffer *ibuf, const char *buf,
                        const size_t bufsize);

#endif
