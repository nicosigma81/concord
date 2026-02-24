#ifndef CONTROL_CODE_H
#define CONTROL_CODE_H

#include "input_buffer.h"

void handle_control_code(struct input_buffer *ibuf, char *linebuf,
                         int *byte_idx_p);

#endif
