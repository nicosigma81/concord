#ifndef SHADER_LOADER_H
#define SHADER_LOADER_H

#include <stdint.h>

int shader_load_from_file(uint32_t *shader_program_id,
                          const char *vertex_src_path,
                          const char *fragment_src_path);

#endif
