#include <ft2build.h>
#include FT_FREETYPE_H

#include <glad/gl.h>
// GLFW include after glad
#include <GLFW/glfw3.h>

#include "application.h"
#include "base.h"
#include "glyph.h"
#include "logging.h"
#include "util.h"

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

// FIXME:
static int g_nrows;
static int g_ncols;
static int g_crow;
static int g_ccol;
static size_t g_sbuf_size;
static uint32_t *g_sbuf;

static void glfw_error_callback(int error, const char *msg) { LOG_ERR(msg); }

static void glfw_key_callback(GLFWwindow *win, int key, int scancode,
                              int action, int mods) {
  if (action == GLFW_PRESS) {
    switch (key) {
    case GLFW_KEY_ESCAPE:
      glfwSetWindowShouldClose(win, GLFW_TRUE);
      break;
    case GLFW_KEY_ENTER:
      if (g_crow + 1 < g_nrows) {
        g_ccol = 0;
        g_crow++;
      }
      break;
    case GLFW_KEY_BACKSPACE:
      if (g_ccol > 0) {
        int idx = (--g_ccol) + g_ncols * g_crow;
        g_sbuf[idx] = 0;
      }
      break;
    default:
      break;
    }
  }
}

static void glfw_char_callback(GLFWwindow *win, unsigned int codepoint) {
  uint32_t idx = g_ccol + g_ncols * g_crow;
  g_sbuf[idx] = codepoint;
  LOG_MESSAGE(LOG_INFO, "'%c' written at (%d,%d)", codepoint, g_ccol, g_crow);
  g_ccol++;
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
  glfwSetCharCallback(app->window, glfw_char_callback);

  glfwGetWindowContentScale(app->window, &app->win_xscale, &app->win_yscale);
  LOG_INFO("GLFW Window created.");

  if (!application_load_font(app, conf->font_path, conf->font_size,
                             FT_ENCODING_UNICODE)) {
    LOG_MESSAGE(LOG_ERROR, "Cannot load font from path %s.", conf->font_path);
    exit(EXIT_FAILURE);
  }

  // TODO: Update these values and app window dimensions upon window resizing
  g_crow = 0;
  g_ccol = 0;
  g_ncols = 64 * app->win_width / app->font_face->size->metrics.max_advance;
  g_nrows = 64 * app->win_height / app->font_face->size->metrics.height;
  g_sbuf_size = g_nrows * (g_ncols + 1);
  g_sbuf = malloc_chk(g_sbuf_size * sizeof(uint32_t));
  memset(g_sbuf, 0, g_sbuf_size);

  LOG_MESSAGE(LOG_INFO, "Terminal window has %d rows, %d cols.", g_nrows,
              g_ncols);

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

  LOG_INFO("Cleaning up...");
  free(g_sbuf);

  glfwDestroyWindow(app->window);
  glfwTerminate();

  FT_Done_Face(app->font_face);
  FT_Done_FreeType(app->ft_library);
}

void application_run(struct application *app) {

  // Initialize render group
  struct render_group grp;
  render_group_load_textures(&grp, app->font_face);
  render_group_init_shaders(&grp);
  render_group_init_buffers(&grp);

  // Enable blending
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

  // ----- Run main loop -----
  LOG_INFO("Starting main loop.");
  double prev_frame_time = 0;
  while (!glfwWindowShouldClose(app->window)) {
    int width, height;
    glfwGetFramebufferSize(app->window, &width, &height);

    // Clear screen
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT);

    // Render line of text
    glUseProgram(grp.shader_program);
    render_group_set_view(&grp, width, height);

    const int delta_y = app->font_face->size->metrics.height / 64;
    for (int row = 0; row < g_nrows; row++) {
      uint32_t *row_ptr = &g_sbuf[row * g_ncols];
      int ypos = app->win_height - delta_y * (row + 1);
      render_text(&grp, g_ncols, row_ptr, 0, ypos, 1);
    }

    glfwSwapBuffers(app->window);
    glfwPollEvents();

    double frame_time = glfwGetTime();
    LOG_MESSAGE(LOG_DEBUG, "%.0f mspf", 1000 * (frame_time - prev_frame_time));
    prev_frame_time = frame_time;
  }

  LOG_INFO("GLFW Window terminated.");
}
