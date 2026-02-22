#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_TRUETYPE_IDS_H

#include <glad/gl.h>
// GLFW include after glad
#include <GLFW/glfw3.h>

#include "base.h"
#include "logging.h"
#include "shader_loader.h"
#include "util.h"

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

int font_face_load(FT_Face *face, const FT_Library ft_lib, const char *fname,
                   const FT_Encoding enc) {
  int err = FT_New_Face(ft_lib, fname, 0, face);
  if (err) {
    LOG_ERR("FT_New_Face.");
    return 0;
  }
  LOG_MESSAGE(
      INFO,
      "FreeType: Font face Roboto-Regular loaded; has %ld faces, %ld glyphs.",
      (*face)->num_faces, (*face)->num_glyphs);

  err = FT_Select_Charmap(*face, enc);
  if (err) {
    LOG_ERR("FT_Select_Charmap.");
    return 0;
  }

  return 1;
}

int font_set_size(FT_Face face, const uint32_t font_size, const float xscale,
                  const float yscale) {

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

static void glfw_error_callback(int error, const char *msg) { LOG_ERR(msg); }

static void glfw_key_callback(GLFWwindow *win, int key, int scancode,
                              int action, int mods) {
  if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
    glfwSetWindowShouldClose(win, GLFW_TRUE);
  }
}

struct glyph {
  uint32_t width;
  uint32_t height;
  int32_t bearing_x;
  int32_t bearing_y;
  uint32_t advance_x;
  uint32_t texture_id;
};

int generate_texture_map(const FT_Face face, struct glyph glyphs[256]) {

  // NOTE: This generates a different texture for each glyph.
  // NOTE: With the help of https://learnopengl.com/In-Practice/Text-Rendering

  // NOTE: Preferably we would generate a single texture for the whole font
  //       bitmap.

  // TODO: Currently only renders ASCII characters

  memset(glyphs, 0, 256 * sizeof(struct glyph));

  FT_UInt prev_glyph = 0;
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  for (int i = 0; i < 256; i++) {

    FT_UInt glyph_id = FT_Get_Char_Index(face, (FT_ULong)i);
    int err = FT_Load_Glyph(face, glyph_id, FT_LOAD_RENDER);
    if (err) {
      LOG_MESSAGE(ERROR, "FT_Load_Glyph cannot load character '%c'", i);
      continue;
    }

    uint32_t advx = face->glyph->advance.x;
    if (FT_HAS_KERNING(face) && prev_glyph && glyph_id) {
      FT_Vector delta;
      err = FT_Get_Kerning(face, prev_glyph, glyph_id, FT_KERNING_DEFAULT,
                           &delta);
      if (err) {
        LOG_MESSAGE(ERROR, "FT_GetKerning cannot read kerning table for '%c'.",
                    i);
        continue;
      }
      advx += (delta.x >> 6);
    }

    uint32_t texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, face->glyph->bitmap.width,
                 face->glyph->bitmap.rows, 0, GL_RED, GL_UNSIGNED_BYTE,
                 face->glyph->bitmap.buffer);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glyphs[i] = (struct glyph){
        .width = face->glyph->bitmap.width,
        .height = face->glyph->bitmap.rows,
        .bearing_x = face->glyph->bitmap_left,
        .bearing_y = face->glyph->bitmap_top,
        .advance_x = advx,
        .texture_id = texture,
    };
  }

  return 1;
}

struct render_group {
  uint32_t VAO;
  uint32_t VBO;
  uint32_t shader_program;
  struct glyph glyph_textures[256];
};

static inline void render_group_init_shaders(struct render_group *grp) {
  if (!shader_load_from_file(&grp->shader_program, "data/shaders/vertex.shader",
                             "data/shaders/fragment.shader")) {
    exitError("shader_load_from_file");
  }
  LOG_INFO("Compiled shaders.");
}

static inline void render_group_init_buffers(struct render_group *grp) {
  glGenVertexArrays(1, &grp->VAO);
  glGenBuffers(1, &grp->VBO);
  glBindVertexArray(grp->VAO);
  glBindBuffer(GL_ARRAY_BUFFER, grp->VBO);

  glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 6 * 4, NULL, GL_DYNAMIC_DRAW);

  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)0);

  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindVertexArray(0);
  LOG_INFO("Set up buffers.");
}

static inline void render_group_load_textures(struct render_group *grp,
                                              const FT_Face face) {
  if (!generate_texture_map(face, grp->glyph_textures)) {
    exitError("generate_texture_map");
  }
}

static inline void render_group_set_view(const struct render_group *grp,
                                         const double w, const double h) {
  // Set orthographic view
  const float orth_proj[4 * 4] = {
      2.0 / w, 0.0f,    0.0f, 0.0f, //
      0.0f,    2.0 / h, 0.0f, 0.0f, //
      0.0f,    0.0f,    1.0f, 0.0f, //
      -1.0f,   -1.0f,   0.0f, 1.0f  //
  };
  glUniformMatrix4fv(glGetUniformLocation(grp->shader_program, "projection"), 1,
                     GL_FALSE, orth_proj);
}

static inline void render_text(const struct render_group *grp, const char *text,
                               float x, float y, float scale) {

  // NOTE: With the help of https://learnopengl.com/In-Practice/Text-Rendering
  // Set text color
  glUniform3f(glGetUniformLocation(grp->shader_program, "color"), 1.0f, 1.0f,
              1.0f);

  glActiveTexture(GL_TEXTURE0);
  glBindVertexArray(grp->VAO);

  for (int i = 0; i < strlen(text); i++) {

    struct glyph gp = grp->glyph_textures[(uint8_t)text[i]];

    // Create two triangles to render a rectangle bounding the bitmap
    float wd = gp.width * scale;
    float ht = gp.height * scale;
    float xp = x + gp.bearing_x * scale;
    float yp = y - (ht - gp.bearing_y * scale);
    float vertices[6][4] = {
        {xp, yp + ht, 0.0f, 0.0f},      //
        {xp, yp, 0.0f, 1.0f},           //
        {xp + wd, yp, 1.0f, 1.0f},      //
        {xp, yp + ht, 0.0f, 0.0f},      //
        {xp + wd, yp, 1.0f, 1.0f},      //
        {xp + wd, yp + ht, 1.0f, 0.0f}, //
    };

    glBindTexture(GL_TEXTURE_2D, gp.texture_id);
    glBindBuffer(GL_ARRAY_BUFFER, grp->VBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDrawArrays(GL_TRIANGLES, 0, 6);

    x += (gp.advance_x >> 6) * scale;
  }
  glBindVertexArray(0);
  glBindTexture(GL_TEXTURE_2D, 0);
}

int main(const int argc, const char *argv[]) {

  // Handle CLI arguments
  // print_args(argc, argv);

  // ----- Initialize logging -----
  log_set_level(INFO);
  log_set_output(stderr);
  LOG_DBG("Log level test!");
  LOG_INFO("Logging initialized.");

  // ----- Initialize FreeType2 -----
  FT_Library ft_library;
  int err = FT_Init_FreeType(&ft_library);
  if (err) {
    exitError("Free Type library initialization.");
  }
  LOG_INFO("Initialized FreeType2 library.");

  // ----- Initialize GLFW -----
  if (!glfwInit()) {
    exitError("glfwInit.");
  }
  glfwSetErrorCallback(glfw_error_callback);

  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

  const int win_width = 1920;
  const int win_height = 1080;
  GLFWwindow *win =
      glfwCreateWindow(win_width, win_height, "Title", NULL, NULL);
  if (!win) {
    exitError("GLFW Window creation failed.");
  }
  glfwMakeContextCurrent(win);
  LOG_INFO("GLFW Window created.");

  float xscale, yscale;
  glfwGetWindowContentScale(win, &xscale, &yscale);

  // ----- Initialize OpenGL Loader -----
  int gl_version = gladLoadGL(glfwGetProcAddress);
  if (gl_version == 0) {
    exitError("Failed to load OpenGL.");
  }
  LOG_MESSAGE(INFO, "Loaded OpenGL %d.%d", GLAD_VERSION_MAJOR(gl_version),
              GLAD_VERSION_MINOR(gl_version));

  // ----- Prepare OpenGL context -----

  // Load some fonts
  FT_Face jet_brains_mono;
  if (!font_face_load(&jet_brains_mono, ft_library,
                      "/usr/share/fonts/TTF/JetBrainsMono-Regular.ttf",
                      FT_ENCODING_UNICODE)) {
    exitError("font_face_load");
  }

  if (!font_set_size(jet_brains_mono, 16, xscale, yscale)) {
    exitError("font_set_size");
  }

  // Initialize render group
  struct render_group jb_mono_font_grp;
  render_group_load_textures(&jb_mono_font_grp, jet_brains_mono);
  render_group_init_shaders(&jb_mono_font_grp);
  render_group_init_buffers(&jb_mono_font_grp);

  // Enable blending
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

  // ----- Run main loop -----
  LOG_INFO("Starting main loop.");
  glfwSetKeyCallback(win, glfw_key_callback);

  double prev_frame_time = 0;
  while (!glfwWindowShouldClose(win)) {
    int width, height;
    glfwGetFramebufferSize(win, &width, &height);

    // Clear screen
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT);

    // Render line of text
    glUseProgram(jb_mono_font_grp.shader_program);
    render_group_set_view(&jb_mono_font_grp, width, height);
    render_text(&jb_mono_font_grp, "JetBrainsMono Regular", 429, 201, 1);
    render_text(&jb_mono_font_grp, "{Test} -> //", 870, 539, 1);

    glfwSwapBuffers(win);
    glfwPollEvents();

    double frame_time = glfwGetTime();
    LOG_MESSAGE(DEBUG, "%.0f mspf", 1000 * (frame_time - prev_frame_time));
    prev_frame_time = frame_time;
  }

  // ----- Cleanup ------
  LOG_INFO("GLFW Window terminated; cleaning up...");

  glfwDestroyWindow(win);
  glfwTerminate();

  FT_Done_Face(jet_brains_mono);
  FT_Done_FreeType(ft_library);

  exit(EXIT_SUCCESS);
}
