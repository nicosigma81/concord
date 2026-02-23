#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include <glad/gl.h>
// GLFW include after glad
#include <GLFW/glfw3.h>

#include "application.h"
#include "glyph.h"
#include "input_buffer.h"
#include "logging.h"
#include "util.h"

// TODO: Replace aborts with better error handling

inline static int _font_set_size(FT_Face face, const uint32_t font_size,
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

  if (app->num_fonts + 1 >= MAX_FONT_NUMBER) {
    LOG_ERR("Maximum number of fonts loaded.");
    return 0;
  }

  FT_Face next_font;
  int err = FT_New_Face(app->ft_library, fname, 0, &next_font);
  if (err) {
    LOG_ERR("FT_New_Face.");
    return 0;
  }
  LOG_MESSAGE(LOG_INFO, "FreeType: Font face %s %s loaded; %ld glyphs.",
              next_font->family_name, next_font->style_name,
              next_font->num_glyphs);

  err = FT_Select_Charmap(next_font, enc);
  if (err) {
    LOG_ERR("FT_Select_Charmap.");
    return 0;
  }

  if (!_font_set_size(next_font, font_size, app->win_xscale, app->win_yscale)) {
    LOG_ERR("font_set_size");
    return 0;
  }
  app->fonts[app->num_fonts++] = next_font;

  return 1;
}

static void glfw_error_callback(int error, const char *msg) { LOG_ERR(msg); }

static void glfw_key_callback(GLFWwindow *win, int key, int scancode,
                              int action, int mods) {

  struct application *app_ctxt = glfwGetWindowUserPointer(win);
  if (action == GLFW_PRESS) {
    switch (key) {
    case GLFW_KEY_ESCAPE:
      glfwSetWindowShouldClose(win, GLFW_TRUE);
      break;
    case GLFW_KEY_ENTER:
      if (app_ctxt->local_echo) {
        input_buf_push_codepoint('\n');
        input_buf_push_codepoint('\r');
        return;
      } else {
        if (write(app_ctxt->mfd, "\r", 1) <= 0) {
          LOG_ERR("Cannot write to master pseudoterminal device.");
        }
      }
      break;
    case GLFW_KEY_BACKSPACE:
      if (app_ctxt->local_echo) {
        input_buf_push_codepoint('\b');
        return;
      } else {
        if (write(app_ctxt->mfd, "\b", 1) <= 0) {
          LOG_ERR("Cannot write to master pseudoterminal device.");
        }
      }
      break;
    default:
      break;
    }
  }
}

static void glfw_char_callback(GLFWwindow *win, unsigned int codepoint) {

  struct application *app_ctxt = glfwGetWindowUserPointer(win);
  if (app_ctxt->local_echo) {
    input_buf_push_codepoint(codepoint);
    return;
  } else {
    // TODO: Suould we be doing IO during a callback like this, or buffering
    // the output and writing it later (like during a POLLOUT event)?
    // NOTE: Endianness matters here... need to figure it out
    char buf[4];
    for (int i = 0; i < 4; i++) {
      buf[i] = 0xff & (codepoint << (8 * i));
    }
    if (write(app_ctxt->mfd, buf, 4) <= 0) {
      LOG_ERR("Cannot write to master pseudoterminal device.");
    }
  }
}

void application_init(struct application *app, const struct config *conf) {

  // ----- Initialize logging -----
  log_set_level(LOG_INFO);
  log_set_output(stderr);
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

  // ----- Load some fonts -----
  // TODO: Should be able to do this by searching available fonts on the system
  // ...package this into a dedicated font loader that tries to do this.
  char *font_path;
  app->num_fonts = 0;
  while ((font_path = conf->font_paths[app->num_fonts]) != NULL) {
    LOG_MESSAGE(LOG_INFO, "Loading font from %s.", font_path);
    if (!application_load_font(app, font_path, conf->font_sizes[app->num_fonts],
                               FT_ENCODING_UNICODE)) {
      LOG_MESSAGE(LOG_ERROR, "Cannot load font from path %s.", font_path);
      exit(EXIT_FAILURE);
    }
  }

  app->active_font = app->fonts[0];
  LOG_MESSAGE(LOG_INFO, "Font %s %s set as active font.",
              app->active_font->family_name, app->active_font->style_name);

  // ----- Initialize Input Buffer -----
  // TODO: Update these values and app window dimensions upon window resizing
  app->local_echo = conf->local_echo;
  app->ncols =
      64 * app->win_width / app->active_font->size->metrics.max_advance;
  app->nrows = 64 * app->win_height / app->active_font->size->metrics.height;
  LOG_MESSAGE(LOG_INFO, "Terminal window has %d rows, %d cols.", app->nrows,
              app->ncols);
  input_buf_init(app->nrows, app->ncols);

  // ----- Initialize OpenGL Loader -----
  int gl_version = gladLoadGL(glfwGetProcAddress);
  if (gl_version == 0) {
    LOG_ERR("Failed to load OpenGL.");
    abort();
  }
  LOG_MESSAGE(LOG_INFO, "Loaded OpenGL %d.%d", GLAD_VERSION_MAJOR(gl_version),
              GLAD_VERSION_MINOR(gl_version));

  // ------ Initialize glyph cache ------
  glyph_cache_init();
  LOG_INFO("Initialized glyph cache.");
}

void application_free(struct application *app) {

  LOG_INFO("Cleaning up...");
  glyph_cache_free();
  input_buf_free();

  glfwDestroyWindow(app->window);
  glfwTerminate();

  for (int i = 0; i < app->num_fonts; i++) {
    FT_Done_Face(app->fonts[i]);
  }
  FT_Done_FreeType(app->ft_library);
}

void application_spawn_shell(struct application *app) {

  // Get access to the pty device, fork a child that spawns a shell, and
  // return as the parent.

  struct termios termios_init;
  if (tcgetattr(STDIN_FILENO, &termios_init) == -1) {
    LOG_ERR("Cannot read original terminal settings.");
    abort();
  }

  struct winsize sl_winsize = {
      .ws_row = app->nrows,         //
      .ws_col = app->ncols,         //
      .ws_xpixel = app->win_width,  //
      .ws_ypixel = app->win_height, //
  };

  app->sln_len = MAX_SL_NAME_LEN;
  pid_t child_id = pty_fork(&app->mfd, app->sl_name, app->sln_len,
                            &termios_init, &sl_winsize);
  if (child_id == -1) {
    LOG_ERR("Cannot fork child.");
    abort();
  }

  if (child_id == 0) {
    // Open a shell
    execlp("/bin/sh", "bin/sh", (char *)NULL);
    abort();
  }

  // NOTE: Only parent returns from this function
}

void application_run_main(struct application *app) {

  // Gain access to the pty pair
  application_spawn_shell(app);

  // Initialize render group
  struct render_group grp;
  render_group_load_textures(&grp, app->active_font);
  render_group_init_shaders(&grp);
  render_group_init_buffers(&grp);

  // Enable blending
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

  // ----- Run render loop -----
  LOG_INFO("Starting main loop.");

  // Set ourselves as the user window pointer in glfw, so that we have access
  // to the application context within callbacks.
  glfwSetWindowUserPointer(app->window, app);

  double prev_frame_time = 0;
  while (!glfwWindowShouldClose(app->window)) {

    // Poll master pseudoterminal device for possibility of IO
    // TODO: Create an integrated event system that can handle both this
    // and the events from glfw.
    struct pollfd pollfds[1] = {
        (struct pollfd){
            .fd = app->mfd,             //
            .events = POLLIN | POLLERR, //
        },
    };
    if (poll(pollfds, 1, 0) > 0) {
      if (pollfds[0].revents & POLLIN) {
        input_buf_read_bytes(app->mfd);
      }

      if (pollfds[0].revents & POLLERR) {
        LOG_ERR("POLLERR on master pty.");
      }
    }

    // Render screen
    int width, height;
    glfwGetFramebufferSize(app->window, &width, &height);

    // Clear screen
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT);

    // Render glyphs
    glUseProgram(grp.shader_program);
    render_group_set_view(&grp, width, height);

    // Set text color
    glUniform3f(glGetUniformLocation(grp.shader_program, "color"), 1.0f, 1.0f,
                1.0f);

    // Initialze glyph textures
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(grp.VAO);

    float xpos = 0;
    float ypos = app->win_height;
    const int delta_y = app->active_font->size->metrics.height / 64;
    for (int row = 0; row < app->nrows; row++) {
      ypos -= delta_y;
      int col = 0;
      uint32_t codepoint;
      while (col < app->ncols && (codepoint = input_buf_at(row, col)) != 0) {
        render_glyph(&grp, codepoint, &xpos, &ypos, 1);
        col++;
      }
      xpos = 0;
    }

    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);

    glfwSwapBuffers(app->window);
    glfwWaitEvents();
    // glfwPollEvents();

    double frame_time = glfwGetTime();
    LOG_MESSAGE(LOG_DEBUG, "%.0f mspf", 1000 * (frame_time - prev_frame_time));
    prev_frame_time = frame_time;
  }

  LOG_INFO("GLFW Window terminated.");
}
