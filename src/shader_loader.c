#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <glad/gl.h>

#include "logging.h"
#include "shader_loader.h"

static inline int load_shader_source(const char *path, const GLenum type,
                                     uint32_t *shader_id) {

  int fd = open(path, O_RDONLY);
  if (fd == -1) {
    LOG_MESSAGE(LOG_ERROR, "Cannot open file %s.\n", path);
    return 1;
  }

  struct stat sb;
  if (fstat(fd, &sb) == -1) {
    LOG_MESSAGE(LOG_ERROR, "Cannot access file %s.\n", path);
    return 1;
  }

  const char *file_ptr = mmap(NULL, sb.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
  if (file_ptr == MAP_FAILED) {
    LOG_MESSAGE(LOG_ERROR, "Cannot map file %s.\n", path);
    return 1;
  }
  LOG_MESSAGE(LOG_DEBUG, "Compiling shader with source\n%s", file_ptr);

  *shader_id = glCreateShader(type);
  glShaderSource(*shader_id, 1, &file_ptr, NULL);

  if (munmap((char *)file_ptr, sb.st_size) == -1) {
    LOG_MESSAGE(LOG_ERROR, "Cannot unmap file %s.\n", path);
    return 1;
  }

  if (close(fd) == -1) {
    LOG_MESSAGE(LOG_ERROR, "Cannot close file %s.\n", path);
    return 1;
  }

  return 0;
}

int shader_load_from_file(uint32_t *shader_program_id,
                          const char *vertex_src_path,
                          const char *fragment_src_path) {

  int compile_success;
  const size_t logsize = 512;
  char info_log[logsize];

  uint32_t vertex_shader_id;
  int err =
      load_shader_source(vertex_src_path, GL_VERTEX_SHADER, &vertex_shader_id);
  if (err) {
    return 0;
  }

  glCompileShader(vertex_shader_id);
  glGetShaderiv(vertex_shader_id, GL_COMPILE_STATUS, &compile_success);
  if (!compile_success) {
    glGetShaderInfoLog(vertex_shader_id, logsize, NULL, info_log);
    LOG_MESSAGE(LOG_ERROR, "glGetShaderInfoLog: %s", info_log);
    return 0;
  }

  uint32_t fragment_shader_id;
  err = load_shader_source(fragment_src_path, GL_FRAGMENT_SHADER,
                           &fragment_shader_id);
  if (err) {
    return 0;
  }

  glCompileShader(fragment_shader_id);
  glGetShaderiv(fragment_shader_id, GL_COMPILE_STATUS, &compile_success);
  if (!compile_success) {
    glGetShaderInfoLog(fragment_shader_id, logsize, NULL, info_log);
    LOG_MESSAGE(LOG_ERROR, "glGetShaderInfoLog: %s", info_log);
    return 0;
  }

  *shader_program_id = glCreateProgram();
  glAttachShader(*shader_program_id, vertex_shader_id);
  glAttachShader(*shader_program_id, fragment_shader_id);
  glLinkProgram(*shader_program_id);
  glGetProgramiv(*shader_program_id, GL_LINK_STATUS, &compile_success);
  if (!compile_success) {
    glGetProgramInfoLog(*shader_program_id, logsize, NULL, info_log);
    LOG_MESSAGE(LOG_ERROR, "glGetProgramInfoLog: %s", info_log);
    return 0;
  }

  glDeleteShader(vertex_shader_id);
  glDeleteShader(fragment_shader_id);

  return 1;
}
