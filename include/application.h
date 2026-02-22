#ifndef APPLICATION_H
#define APPLICATION_H

#include <ft2build.h>
#include FT_FREETYPE_H

#include <GLFW/glfw3.h>

#define MAX_FONT_NUMBER 64

struct application {
  int win_width;
  int win_height;
  float win_xscale;
  float win_yscale;
  GLFWwindow *window;

  int ncols;
  int nrows;

  FT_Library ft_library;
  int num_fonts;
  FT_Face fonts[MAX_FONT_NUMBER];
  FT_Face active_font;
};

struct config {
  int horizontal_resolution;
  int vertical_resolution;
  int font_sizes[MAX_FONT_NUMBER];
  char *font_paths[MAX_FONT_NUMBER];
  int local_echo;
};

void application_init(struct application *app, const struct config *conf);
void application_free(struct application *app);

int application_load_font(struct application *app, const char *fname,
                          const uint32_t font_size, const FT_Encoding enc);

void application_run(struct application *app);

#endif
