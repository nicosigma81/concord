#include <stdio.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include <glad/gl.h>
// GLFW include after glad
#include <GLFW/glfw3.h>

#include "base.h"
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

static void glfw_error_callback(int error, const char *msg) { LOG_ERR(msg); }

static void glfw_key_callback(GLFWwindow *win, int key, int scancode,
                              int action, int mods) {
  if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
    glfwSetWindowShouldClose(win, GLFW_TRUE);
  }
}

int main(const int argc, const char *argv[]) {

  // Handle CLI arguments
  // print_args(argc, argv);

  // Initialize logging
  log_set_level(DEBUG);
  log_set_output(stderr);
  LOG_DBG("Log level test!");
  LOG_INFO("Logging initialized.");

  // Load FreeType2 library
  FT_Library ft_library;

  int err = FT_Init_FreeType(&ft_library);
  if (err) {
    exitError("Free Type library initialization.");
  }
  LOG_INFO("Initialized FreeType2 library.");

  FT_Face face;
  err = FT_New_Face(ft_library, "/usr/share/fonts/TTF/Roboto-Regular.ttf", 0,
                    &face);
  if (err) {
    exitError("FT_New_Face.");
  }
  LOG_MESSAGE(
      INFO,
      "FreeType: Font face Roboto-Regular loaded; has %ld faces, %ld glyphs.",
      face->num_faces, face->num_glyphs);

  err = FT_Set_Pixel_Sizes(face, 0, 16);
  if (err) {
    exitError("FT_Set_Pixel_Sizes.");
  }

  // Initialize GLFW
  if (!glfwInit()) {
    exitError("glfwInit.");
  }
  glfwSetErrorCallback(glfw_error_callback);

  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  GLFWwindow *win = glfwCreateWindow(640, 480, "Title", NULL, NULL);
  if (!win) {
    glfwTerminate();
    exitError("GLFW Window creation failed.");
  }
  glfwMakeContextCurrent(win);
  LOG_INFO("GLFW Window created.");

  // Initialize OpenGL Loader with glad
  int gl_version = gladLoadGL(glfwGetProcAddress);
  if (gl_version == 0) {
    exitError("Failed to load OpenGL.");
  }
  LOG_MESSAGE(INFO, "Loaded OpenGL %d.%d", GLAD_VERSION_MAJOR(gl_version),
              GLAD_VERSION_MINOR(gl_version));

  LOG_INFO("Starting main loop.");
  glfwSetKeyCallback(win, glfw_key_callback);
  while (!glfwWindowShouldClose(win)) {

    int width, height;
    glfwGetFramebufferSize(win, &width, &height);

    // Clear screen
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT);

    glfwSwapBuffers(win);
    glfwPollEvents();
  }

  LOG_INFO("GLFW Window terminated; cleaning up...");
  glfwDestroyWindow(win);
  glfwTerminate();

  exit(EXIT_SUCCESS);
}
