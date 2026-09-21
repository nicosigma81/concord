#ifndef APPLICATION_H
#define APPLICATION_H

#include <ft2build.h>
#include FT_FREETYPE_H

#include <GLFW/glfw3.h>

#include "input_buffer.h"

#define MAX_FONT_NUMBER 64
#define MAX_SL_NAME_LEN 200

struct application {
  int win_width;
  int win_height;
  float win_xscale;
  float win_yscale;
  GLFWwindow *window;

  FT_Library ft_library;
  int num_fonts;
  FT_Face fonts[MAX_FONT_NUMBER];
  FT_Face active_font;

  uint32_t blink_duration;
  struct input_buffer ibuf;
  struct data_buffer dbuf;

  int mfd;
  size_t sln_len;
  char sl_name[MAX_SL_NAME_LEN];

  pid_t child_pid;
  const char *prog;
};

struct config {
  int cursor_blink_duration;
  int horizontal_resolution;
  int vertical_resolution;
  int font_sizes[MAX_FONT_NUMBER];
  char *font_paths[MAX_FONT_NUMBER];
  const char *program_path;
};

void application_init(struct application *app, const struct config *conf);
void application_free(struct application *app);

int application_load_font(struct application *app, const char *fname,
                          const uint32_t font_size, const FT_Encoding enc);

void application_run_main(struct application *app);

#endif
