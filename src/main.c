#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_TRUETYPE_IDS_H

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

int font_face_set_unicode(FT_Face face) {
  // Set unicode charmap
  FT_CharMap matchingCharmap;
  for (int i = 0; i < face->num_charmaps; i++) {
    FT_CharMap charmap = face->charmaps[i];
    if (charmap->platform_id == TT_PLATFORM_MICROSOFT &&
        charmap->encoding_id == TT_MS_ID_UNICODE_CS) {
      matchingCharmap = charmap;
      break;
    }
  }

  if (!matchingCharmap) {
    LOG_ERR("Cannot find unicode charmap.");
    return 1;
  }
  int err = FT_Set_Charmap(face, matchingCharmap);
  if (err) {
    LOG_ERR("FT_Set_Charmap.");
    return 1;
  }
  return 0;
}

int font_face_load(FT_Face *face, const FT_Library ft_lib, const char *fname,
                   const uint32_t font_size, const uint32_t hdpi,
                   const uint32_t vdpi, const FT_Encoding enc) {
  int err = FT_New_Face(ft_lib, fname, 0, face);
  if (err) {
    exitError("FT_New_Face.");
  }
  LOG_MESSAGE(
      INFO,
      "FreeType: Font face Roboto-Regular loaded; has %ld faces, %ld glyphs.",
      (*face)->num_faces, (*face)->num_glyphs);

  err = FT_Set_Char_Size(*face, 0, font_size * 64, hdpi, vdpi);
  if (err) {
    LOG_ERR("FT_Set_Pixel_Sizes.");
    return 1;
  }

  err = FT_Select_Charmap(*face, enc);
  if (err) {
    LOG_ERR("FT_Select_Charmap.");
    return 1;
  }

  return 0;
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
  uint32_t advance;
  uint32_t texture_id;
};

int generate_texture_map(const FT_Face face, struct glyph glyphs[256]) {

  // NOTE: This generates a different texture for each glyph.
  // NOTE: With the help of https://learnopengl.com/In-Practice/Text-Rendering

  // TODO: Preferably we would generate a single texture for the whole font
  //       bitmap.

  memset(glyphs, 0, 256 * sizeof(struct glyph));

  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  for (uint8_t i = 0; i < 128; i++) {

    FT_UInt glyph_id = FT_Get_Char_Index(face, (FT_ULong)i);
    int err = FT_Load_Glyph(face, glyph_id, FT_LOAD_RENDER);
    if (err) {
      return 1;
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
        .advance = face->glyph->advance.x,
        .texture_id = texture,
    };
  }

  return 0;
}

static inline int opengl_compile_shaers(uint32_t *vertex_shader,
                                        uint32_t *fragment_shader,
                                        uint32_t *shader_program) {
  // NOTE: With the help of https://learnopengl.com/In-Practice/Text-Rendering

  const char *vertex_shader_src =
      "#version 330 core\n"
      "layout (location = 0) in vec4 vert;\n"
      "out vec2 texCoords;\n"
      "uniform mat4 projection;\n"
      "void main() {\n"
      "    gl_Position = projection * vec4(vert.xy, 0.0, 1.0);\n"
      "    texCoords = vert.zw;\n"
      "}\0";

  const char *fragment_shader_src =
      "#version 330 core\n"
      "in vec2 texCoords;\n"
      "out vec4 FragColor;\n"
      "uniform sampler2D glyph;\n"
      "uniform vec3 color;\n"
      "void main() {\n"
      "    vec4 sample = vec4(1.0, 1.0, 1.0, texture(glyph, texCoords).r);\n"
      "    FragColor = vec4(color, 1.0) * sample;\n"
      "}\0";

  *vertex_shader = glCreateShader(GL_VERTEX_SHADER);
  glShaderSource(*vertex_shader, 1, &vertex_shader_src, NULL);
  glCompileShader(*vertex_shader);

  int compile_success;
  const size_t logsize = 512;
  char info_log[logsize];
  glGetShaderiv(*vertex_shader, GL_COMPILE_STATUS, &compile_success);
  if (!compile_success) {
    glGetShaderInfoLog(*vertex_shader, logsize, NULL, info_log);
    LOG_MESSAGE(ERROR, "glGetShaderInfoLog: %s", info_log);
    return 1;
  }

  *fragment_shader = glCreateShader(GL_FRAGMENT_SHADER);
  glShaderSource(*fragment_shader, 1, &fragment_shader_src, NULL);
  glCompileShader(*fragment_shader);
  glGetShaderiv(*fragment_shader, GL_COMPILE_STATUS, &compile_success);
  if (!compile_success) {
    glGetShaderInfoLog(*fragment_shader, logsize, NULL, info_log);
    LOG_MESSAGE(ERROR, "glGetShaderInfoLog: %s", info_log);
    return 1;
  }

  *shader_program = glCreateProgram();
  glAttachShader(*shader_program, *vertex_shader);
  glAttachShader(*shader_program, *fragment_shader);
  glLinkProgram(*shader_program);
  glGetProgramiv(*shader_program, GL_LINK_STATUS, &compile_success);
  if (!compile_success) {
    glGetProgramInfoLog(*shader_program, logsize, NULL, info_log);
    LOG_MESSAGE(ERROR, "glGetProgramInfoLog: %s", info_log);
    return 1;
  }

  return 0;
}

void render_text(const uint32_t shader_program, uint32_t vao, uint32_t vbo,
                 const struct glyph glyphs[256], const char *text, float x,
                 float y, float scale) {

  // NOTE: With the help of https://learnopengl.com/In-Practice/Text-Rendering

  // Set text color
  glUniform3f(glGetUniformLocation(shader_program, "color"), 1.0f, 1.0f, 1.0f);

  glActiveTexture(GL_TEXTURE0);
  glBindVertexArray(vao);

  for (int i = 0; i < strlen(text); i++) {

    struct glyph gp = glyphs[(uint8_t)text[i]];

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
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDrawArrays(GL_TRIANGLES, 0, 6);

    x += (gp.advance >> 6) * scale;
  }
  glBindVertexArray(0);
  glBindTexture(GL_TEXTURE_2D, 0);
}

int main(const int argc, const char *argv[]) {

  // Handle CLI arguments
  // print_args(argc, argv);

  // ----- Initialize logging -----
  log_set_level(DEBUG);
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

  // Load some fonts
  const uint32_t screen_dpi = 96;

  FT_Face roboto_regular;
  err = font_face_load(&roboto_regular, ft_library,
                       "/usr/share/fonts/TTF/Roboto-Regular.ttf", 24,
                       screen_dpi, screen_dpi, FT_ENCODING_UNICODE);
  if (err) {
    exitError("Cannot load Roboto Regular.");
  }

  FT_Face jet_brains_mono;
  err = font_face_load(&jet_brains_mono, ft_library,
                       "/usr/share/fonts/TTF/JetBrainsMono-Regular.ttf", 16,
                       screen_dpi, screen_dpi, FT_ENCODING_UNICODE);
  if (err) {
    exitError("Cannot load JetBrainsMono Regular.");
  }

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
    glfwTerminate();
    exitError("GLFW Window creation failed.");
  }
  glfwMakeContextCurrent(win);
  LOG_INFO("GLFW Window created.");

  // ----- Initialize OpenGL Loader -----
  int gl_version = gladLoadGL(glfwGetProcAddress);
  if (gl_version == 0) {
    exitError("Failed to load OpenGL.");
  }
  LOG_MESSAGE(INFO, "Loaded OpenGL %d.%d", GLAD_VERSION_MAJOR(gl_version),
              GLAD_VERSION_MINOR(gl_version));

  // ----- Prepare OpenGL context -----
  // Generate glyph textures
  struct glyph roboto_glyph_textures[256];
  err = generate_texture_map(roboto_regular, roboto_glyph_textures);
  if (err) {
    exit(EXIT_FAILURE);
  }

  struct glyph jbmono_glyph_textures[256];
  err = generate_texture_map(jet_brains_mono, jbmono_glyph_textures);
  if (err) {
    exit(EXIT_FAILURE);
  }

  FT_Done_Face(roboto_regular);
  FT_Done_Face(jet_brains_mono);
  FT_Done_FreeType(ft_library);

  // Compile shaders
  uint32_t vertex_shader;
  uint32_t fragment_shader;
  uint32_t shader_program;
  err =
      opengl_compile_shaers(&vertex_shader, &fragment_shader, &shader_program);
  if (err) {
    exit(EXIT_FAILURE);
  }
  LOG_INFO("Compiled shaders.");

  // Enable blending
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

  // Set up buffers for text rendering
  uint32_t VAO, VBO;
  glGenVertexArrays(1, &VAO);
  glGenBuffers(1, &VBO);
  glBindVertexArray(VAO);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);

  glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 6 * 4, NULL, GL_DYNAMIC_DRAW);

  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)0);

  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindVertexArray(0);

  // ----- Run main loop -----
  LOG_INFO("Starting main loop.");
  glfwSetKeyCallback(win, glfw_key_callback);
  while (!glfwWindowShouldClose(win)) {
    int width, height;
    glfwGetFramebufferSize(win, &width, &height);

    // Clear screen
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT);

    // Set orthographic view
    // [ a 0 0 0 ]
    // [ 0 b 0 0 ]
    // [ 0 0 1 0 ]
    // [ 0 0 0 1 ]
    const float orth_proj[4 * 4] = {
        2.0 / width, 0.0f,         0.0f, 0.0f, //
        0.0f,        2.0 / height, 0.0f, 0.0f, //
        0.0f,        0.0f,         1.0f, 0.0f, //
        -1.0f,       -1.0f,        0.0f, 1.0f  //
    };
    glUseProgram(shader_program);
    glUniformMatrix4fv(glGetUniformLocation(shader_program, "projection"), 1,
                       GL_FALSE, orth_proj);
    if (glGetError() != GL_NO_ERROR) {
      exitError("glUniformMatrix4fv.");
    }

    // Render line of text
    render_text(shader_program, VAO, VBO, roboto_glyph_textures,
                "Roboto Regular", 470, 390, 1);
    render_text(shader_program, VAO, VBO, jbmono_glyph_textures,
                "JetBrainsMono Regular", 870, 539, 1);

    glfwSwapBuffers(win);
    glfwPollEvents();
  }

  // ----- Cleanup ------
  LOG_INFO("GLFW Window terminated; cleaning up...");

  glDeleteShader(vertex_shader);
  glDeleteShader(fragment_shader);

  glfwDestroyWindow(win);
  glfwTerminate();

  exit(EXIT_SUCCESS);
}
