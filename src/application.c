#include <ft2build.h>
#include FT_FREETYPE_H

#include <glad/gl.h>
// GLFW include after glad
#include <GLFW/glfw3.h>

#include "application.h"
#include "logging.h"

static void glfw_error_callback(int error, const char *msg) { LOG_ERR(msg); }

static void glfw_key_callback(GLFWwindow *win, int key, int scancode,
                              int action, int mods) {
  if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
    glfwSetWindowShouldClose(win, GLFW_TRUE);
  }
}

inline static int font_set_size(FT_Face face, const uint32_t font_size,
                                const float xscale, const float yscale) {

  uint32_t nominal_dpi = 72;
  uint32_t font_size_inches = font_size * 72;
  uint32_t pix_width = font_size_inches * xscale / nominal_dpi;
  uint32_t pix_height = font_size_inches * yscale / nominal_dpi;

  int err = FT_Set_Pixel_Sizes(face, pix_width, pix_height);
  if (err) {
    LOG_ERR("FT_Set_Pixel_Sizes.");
    return 0;
  }
  return 1;
}

int application_load_font(struct application *app, const char *fname,
                          const uint32_t font_size, const FT_Encoding enc) {
  int err = FT_New_Face(app->ft_library, fname, 0, &app->font_face);
  if (err) {
    LOG_ERR("FT_New_Face.");
    return 0;
  }
  LOG_MESSAGE(
      LOG_INFO,
      "FreeType: Font face Roboto-Regular loaded; has %ld faces, %ld glyphs.",
      app->font_face->num_faces, app->font_face->num_glyphs);

  err = FT_Select_Charmap(app->font_face, enc);
  if (err) {
    LOG_ERR("FT_Select_Charmap.");
    return 0;
  }

  if (!font_set_size(app->font_face, font_size, app->win_xscale,
                     app->win_yscale)) {
    LOG_ERR("font_set_size");
    return 0;
  }

  return 1;
}

void application_init(struct application *app, const struct config *conf) {

  // ----- Initialize logging -----
  log_set_level(LOG_INFO);
  log_set_output(stderr);
  LOG_DBG("Log level test!");
  LOG_INFO("Logging initialized.");

  // ----- Initialize FreeType2 -----
  int err = FT_Init_FreeType(&app->ft_library);
  if (err) {
    LOG_ERR("FT_Init_FreeType.");
    abort();
  }
  LOG_INFO("Initialized FreeType2 library.");

  // ----- Initialize GLFW -----
  if (!glfwInit()) {
    LOG_ERR("glfwInit.");
    abort();
  }
  glfwSetErrorCallback(glfw_error_callback);

  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

  app->win_width = conf->horizontal_resolution;
  app->win_height = conf->vertical_resolution;
  app->window =
      glfwCreateWindow(app->win_width, app->win_height, "Title", NULL, NULL);
  if (!app->window) {
    LOG_ERR("GLFW Window creation failed.");
    abort();
  }
  glfwMakeContextCurrent(app->window);
  glfwSetKeyCallback(app->window, glfw_key_callback);

  glfwGetWindowContentScale(app->window, &app->win_xscale, &app->win_yscale);
  LOG_INFO("GLFW Window created.");

  if (!application_load_font(app, conf->font_path, conf->font_size,
                             FT_ENCODING_UNICODE)) {
    LOG_MESSAGE(LOG_ERROR, "Cannot load font from path %s.", conf->font_path);
    exit(EXIT_FAILURE);
  }

  // ----- Initialize OpenGL Loader -----
  int gl_version = gladLoadGL(glfwGetProcAddress);
  if (gl_version == 0) {
    LOG_ERR("Failed to load OpenGL.");
    abort();
  }
  LOG_MESSAGE(LOG_INFO, "Loaded OpenGL %d.%d", GLAD_VERSION_MAJOR(gl_version),
              GLAD_VERSION_MINOR(gl_version));
}

void application_free(struct application *app) {
  glfwDestroyWindow(app->window);
  glfwTerminate();

  FT_Done_Face(app->font_face);
  FT_Done_FreeType(app->ft_library);
}
