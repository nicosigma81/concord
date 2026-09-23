#include <ctype.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include <glad/gl.h>
// GLFW include after glad
#include <GLFW/glfw3.h>

#include "application.h"
#include "control_code.h"
#include "glyph.h"
#include "input_buffer.h"

#include "logging.h"
#include "util.h"

// TODO: Get some better color processing
// TODO: Replace aborts with better error handling

static inline int font_set_size(FT_Face face, const uint32_t font_size,
                                const float xscale, const float yscale) {

  uint32_t nominal_dpi = 72;
  uint32_t font_size_inches = font_size * 72;
  uint32_t pix_width = font_size_inches * xscale / nominal_dpi;
  uint32_t pix_height = font_size_inches * yscale / nominal_dpi;

  int err = FT_Set_Pixel_Sizes(face, pix_width, pix_height);
  if (err) {
    LOG_ERR("FT_Set_Pixel_Sizes.");
    return -1;
  }
  return 0;
}

int application_load_font(struct application *app, const char *fname,
                          const uint32_t font_size, const FT_Encoding enc) {

  if (app->num_fonts + 1 >= MAX_FONT_NUMBER) {
    LOG_ERR("Maximum number of fonts loaded.");
    return 0;
  }

  FT_Face next_font;
  if (FT_New_Face(app->ft_library, fname, 0, &next_font) != 0) {
    LOG_ERR("FT_New_Face.");
    return 0;
  }
  LOG_MESSAGE(LOG_INFO, "FreeType: Font face %s %s loaded; %ld glyphs.",
              next_font->family_name, next_font->style_name,
              next_font->num_glyphs);

  if (FT_Select_Charmap(next_font, enc) != 0) {
    LOG_ERR("FT_Select_Charmap.");
    return 0;
  }

  if (font_set_size(next_font, font_size, app->win_xscale, app->win_yscale) !=
      0) {
    LOG_ERR("font_set_size");
    return 0;
  }
  app->fonts[app->num_fonts++] = next_font;

  return 1;
}

static void glfw_error_callback(int error, const char *msg) { LOG_ERR(msg); }

static void glfw_key_callback(GLFWwindow *win, int key, int scancode,
                              int action, int mods) {

  char ctrl;
  if (action == GLFW_PRESS) {
    switch (key) {
    case GLFW_KEY_ESCAPE:
      glfwSetWindowShouldClose(win, GLFW_TRUE);
      break;
    case GLFW_KEY_ENTER:
      ctrl = '\r';
      break;
    case GLFW_KEY_BACKSPACE:
      ctrl = '\b';
      break;
    default:
      break;
    }
  }

  struct application *app_ctxt = glfwGetWindowUserPointer(win);
  if (write(app_ctxt->mfd, &ctrl, 1) <= 0) {
    LOG_MESSAGE(LOG_ERROR, "Cannot write '%c' to master pseudoterminal device.",
                ctrl);
  }
}

static void glfw_char_callback(GLFWwindow *win, unsigned int codepoint) {

  struct application *app_ctxt = glfwGetWindowUserPointer(win);
  // TODO: Suould we be doing IO during a callback like this, or buffering
  // the output and writing it later (like during a POLLOUT event)?

  char ch = (char)codepoint;
  if (write(app_ctxt->mfd, &ch, 1) <= 0) {
    LOG_ERR("Cannot write to master pseudoterminal device.");
  }
}

void application_init(struct application *app, const struct config *conf) {

  // ----- Initialize logging -----
  log_set_level(LOG_INFO);
  log_set_output(stderr);
  LOG_INFO("Logging initialized.");

  // ----- Load config -----
  app->blink_duration = conf->cursor_blink_duration;
  app->win_width = conf->horizontal_resolution;
  app->win_height = conf->vertical_resolution;
  app->prog = conf->program_path;

  // ----- Initialize FreeType2 -----
  if (FT_Init_FreeType(&app->ft_library) != 0) {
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
  int ncols = 64 * app->win_width / app->active_font->size->metrics.max_advance;
  int nrows = 64 * app->win_height / app->active_font->size->metrics.height;
  LOG_MESSAGE(LOG_INFO, "Terminal window has %d rows, %d cols.", nrows, ncols);

  input_buf_init(&app->ibuf, nrows, ncols);

  // ------ Initialize glyph cache ------
  glyph_cache_init(1024);
  LOG_INFO("Initialized glyph cache.");

  // ----- Initialize OpenGL Loader -----
  int gl_version = gladLoadGL(glfwGetProcAddress);
  if (gl_version == 0) {
    LOG_ERR("Failed to load OpenGL.");
    abort();
  }
  LOG_MESSAGE(LOG_INFO, "Loaded OpenGL %d.%d", GLAD_VERSION_MAJOR(gl_version),
              GLAD_VERSION_MINOR(gl_version));

  // Enable blending
  // TODO: When i the best time to enable this?
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void application_free(struct application *app) {

  LOG_INFO("Cleaning up...");
  glyph_cache_free();
  input_buf_free(&app->ibuf);

  glfwDestroyWindow(app->window);
  glfwTerminate();

  for (int i = 0; i < app->num_fonts; i++) {
    FT_Done_Face(app->fonts[i]);
  }
  FT_Done_FreeType(app->ft_library);
}

static inline int read_bytes(struct input_buffer *ibuf, const int fd) {

  // NOTE: This currently assumes that any escape sequences fit in the buffer
  // we allocate here. This may require changing the "handle_control_code"
  // functionality to modally work one character at a time (like it is supposed
  // to).

  size_t bufsz = 1024;
  char *buf = malloc_chk(bufsz);

  ssize_t bytes_read = read(fd, buf, bufsz);
  if (bytes_read <= 0) {
    LOG_ERR("Failed to read input.");
    free(buf);
    return -1;
  }

  int i = 0;
  while (i < bytes_read) {
    // TODO: Defer handling of these control chars until rendering
    if (iscntrl(buf[i])) {

      struct control_code cc = {};
      int offset = parse_control_code(&cc, &buf[i], bytes_read - i);
      if (offset <= 0) {
        continue;
      }

      LOG_MESSAGE(LOG_DEBUG, "Read control character ^%c.",
                  C0_CARET_NOTATION(buf[i]));

      handle_control_code(ibuf, &cc);
      i += offset;

    } else {
      LOG_MESSAGE(LOG_DEBUG, "Read character %c.", buf[i]);

      // FIXME: This is only capable of recieving ASCII characters as input
      // Need to be able to decode unicode in order to fix this
      uint32_t codepoint = buf[i];
      if (codepoint >= 256) {
        break;
      }

      input_buffer_push_codepoint(ibuf, codepoint);
      ++i;
    }
  }

  free(buf);
  return bytes_read;
}

static inline void poll_pty_input(struct application *app) {

  struct pollfd pollfds[1] = {
      (struct pollfd){
          .fd = app->mfd,
          .events = POLLIN | POLLERR,
      },
  };
  if (poll(pollfds, 1, 0) > 0) {
    if (pollfds[0].revents & POLLIN) {
      read_bytes(&app->ibuf, app->mfd);
    }

    if (pollfds[0].revents & POLLERR) {
      LOG_ERR("POLLERR on master pty.");
    }
  }
}

static inline int poll_has_child_exited(struct application *app) {
  int proc_status;
  return (app->child_pid == waitpid(app->child_pid, &proc_status, WNOHANG));
}

static inline void draw_screen(struct application *app,
                               const struct render_target *render_target,
                               const RGBd_t bg_color, const RGBd_t text_color) {

  float xpos = 0;
  float ypos = app->win_height;
  for (int row = 0; row < app->ibuf.nrows; row++) {
    ypos -= render_target->cell_ht;
    int col = 0;
    uint32_t codepoint;
    while (col < app->ibuf.ncols &&
           (codepoint = input_buf_at(&app->ibuf, row, col)) != 0) {

      if (codepoint == 0)
        continue;

      render_background(render_target, xpos, ypos, bg_color);
      render_glyph(render_target, codepoint, xpos, ypos, text_color);

      xpos += render_target->cell_wd;
      col++;
    }

    // Draw the cursor
    if (row == app->ibuf.crow && col == app->ibuf.ccol) {
      double current_time = glfwGetTime();
      if ((int)(1000 * current_time) % (2 * app->blink_duration) <
          app->blink_duration) {
        render_background(render_target, xpos, ypos, WHITE);
      } else {
        render_background(render_target, xpos, ypos, bg_color);
      }
    }

    xpos = 0;
  }
}

static inline void draw_debug_info(struct application *app,
                                   const struct render_target *render_target,
                                   const double frame_time,
                                   const double ms_elapsed) {

  // TODO: De-duplicate this
  char txt[12];
  snprintf(txt, 12, "%.0f mspf", ms_elapsed);
  float text_x = app->win_width - render_target->cell_wd * strlen(txt) -
                 render_target->cell_ht;
  float text_y = app->win_height - render_target->cell_ht;
  render_text(render_target, txt, text_x, text_y, BLUE);

  snprintf(txt, 12, "%.0f fps", 1000 / ms_elapsed);
  text_x = app->win_width - render_target->cell_wd * strlen(txt) -
           render_target->cell_ht;
  text_y = app->win_height - 2 * render_target->cell_ht;
  render_text(render_target, txt, text_x, text_y, BLUE);

  snprintf(txt, 12, "%3.1f%% hits", 100 * glyph_cache_get_hit_ratio());
  text_x = app->win_width - render_target->cell_wd * strlen(txt) -
           render_target->cell_ht;
  text_y = app->win_height - 3 * render_target->cell_ht;
  render_text(render_target, txt, text_x, text_y, BLUE);
}

void application_run_main(struct application *app) {

  struct render_target active_font_render_target;
  render_target_init(&active_font_render_target, app->active_font);

  // Set ourselves as the user window pointer in glfw, so that we have access
  // to the application context within callbacks.
  glfwSetWindowUserPointer(app->window, app);

  // NOTE: What the default swap interval (how many monitor refreshes glfw
  // should wait before swapping the buffers) depends on the platform. On
  // linux, it seems to be 1 by default (i.e. vsync enabled by default).
  glfwSwapInterval(1);

  double prev_frame_time = 0;
  LOG_INFO("Starting main loop.");
  while (!glfwWindowShouldClose(app->window)) {

    // Log framerate
    double frame_time = glfwGetTime();
    double ms_elapsed = 1000 * (frame_time - prev_frame_time);
    prev_frame_time = frame_time;

    // Poll system to see if the child process running
    // the shell has exited
    if (poll_has_child_exited(app)) {
      // If it has, close the window
      LOG_INFO("Closing GLFW window...");
      glfwSetWindowShouldClose(app->window, GLFW_TRUE);
    }

    // Poll master pseudoterminal device for possibility of IO
    // TODO: Create an integrated event system that can handle both this
    // and the events from glfw.
    poll_pty_input(app);

    // NOTE: This snippet getting the framebuffer size was from the glfw
    // example code. Do we really have to do this every time we loop? Would
    // it not be sufficient to handle resizing events with a callback?
    int width, height;
    glfwGetFramebufferSize(app->window, &width, &height);
    render_set_orthographic_view(&active_font_render_target, width, height);

    // Draw the input buffer to the screen
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(active_font_render_target.shader_program);

    draw_screen(app, &active_font_render_target, BLACK, WHITE);
    draw_debug_info(app, &active_font_render_target, frame_time, ms_elapsed);

    glfwPollEvents();
    glfwSwapBuffers(app->window);
  }

  LOG_INFO("GLFW Window terminated.");
}
