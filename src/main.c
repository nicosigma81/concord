#include <glad/gl.h>
// GLFW include after glad
#include <GLFW/glfw3.h>

#include "application.h"
#include "base.h"
#include "glyph.h"
#include "logging.h"

void exitError(const char *msg) {
  LOG_ERR(msg);
  exit(EXIT_FAILURE);
}

void print_args(const int argc, const char *argv[]) {
  string_t args[argc];
  for (int i = 0; i < argc; i++) {
    string_from_cstr(&args[i], argv[i]);
  }

  for (int i = 0; i < argc; i++) {
    printf("%s, ", args[i].bytes);
    string_free(&args[i]);
  }
  printf("\n");
}

int main(const int argc, const char *argv[]) {

  // Handle CLI arguments
  // print_args(argc, argv);

  struct config conf = {
      .horizontal_resolution = 1920,
      .vertical_resolution = 1080,
      .font_size = 16,
      .font_path = "/usr/share/fonts/TTF/JetBrainsMono-Regular.ttf",
  };

  struct application app;
  application_init(&app, &conf);

  // Initialize render group
  struct render_group grp;
  render_group_load_textures(&grp, app.font_face);
  render_group_init_shaders(&grp);
  render_group_init_buffers(&grp);

  // Enable blending
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

  // ----- Run main loop -----
  LOG_INFO("Starting main loop.");
  double prev_frame_time = 0;
  while (!glfwWindowShouldClose(app.window)) {
    int width, height;
    glfwGetFramebufferSize(app.window, &width, &height);

    // Clear screen
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT);

    // Render line of text
    glUseProgram(grp.shader_program);
    render_group_set_view(&grp, width, height);
    render_text(&grp, "JetBrainsMono Regular", 429, 201, 1);
    render_text(&grp, "{Test} -> //", 870, 539, 1);

    glfwSwapBuffers(app.window);
    glfwPollEvents();

    double frame_time = glfwGetTime();
    LOG_MESSAGE(LOG_DEBUG, "%.0f mspf", 1000 * (frame_time - prev_frame_time));
    prev_frame_time = frame_time;
  }

  // ----- Cleanup ------
  LOG_INFO("GLFW Window terminated; cleaning up...");
  application_free(&app);

  exit(EXIT_SUCCESS);
}
