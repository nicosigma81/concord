#ifndef APPLICATION_H
#define APPLICATION_H

#include <ft2build.h>
#include FT_FREETYPE_H

#include <GLFW/glfw3.h>

struct application {
  int win_width;
  int win_height;
  float win_xscale;
  float win_yscale;
  GLFWwindow *window;

  FT_Library ft_library;
  FT_Face font_face;
};

struct config {
  int horizontal_resolution;
  int vertical_resolution;
  int font_size;
  char *font_path;
};

void application_init(struct application *app, const struct config *conf);
void application_free(struct application *app);

int application_load_font(struct application *app, const char *fname,
                          const uint32_t font_size, const FT_Encoding enc);

void application_run(struct application *app);

#endif
