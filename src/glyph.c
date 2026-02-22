#include <ft2build.h>
#include FT_FREETYPE_H

#include <glad/gl.h>
// GLFW include after glad
#include <GLFW/glfw3.h>

#include "glyph.h"
#include "logging.h"
#include "shader_loader.h"

static inline int generate_texture_map(const FT_Face face,
                                       struct glyph glyphs[256]) {

  // NOTE: This generates a different texture for each glyph.
  // NOTE: With the help of https://learnopengl.com/In-Practice/Text-Rendering

  // NOTE: Preferably we would generate a single texture for the whole font
  //       bitmap.

  // TODO: Currently only renders ASCII characters
  // TODO: Can separate glyph texture generation from creation of the OpenGL
  //       texture in memory using the glyph struct data.

  memset(glyphs, 0, 256 * sizeof(struct glyph));

  FT_UInt prev_glyph = 0;
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  for (int i = 0; i < 256; i++) {

    FT_UInt glyph_id = FT_Get_Char_Index(face, (FT_ULong)i);
    int err = FT_Load_Glyph(face, glyph_id, FT_LOAD_RENDER);
    if (err) {
      LOG_MESSAGE(LOG_ERROR, "FT_Load_Glyph cannot load character '%c'", i);
      continue;
    }

    uint32_t advx = face->glyph->advance.x;
    if (FT_HAS_KERNING(face) && prev_glyph && glyph_id) {
      FT_Vector delta;
      err = FT_Get_Kerning(face, prev_glyph, glyph_id, FT_KERNING_DEFAULT,
                           &delta);
      if (err) {
        LOG_MESSAGE(LOG_ERROR,
                    "FT_GetKerning cannot read kerning table for '%c'.", i);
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

inline void render_group_init_shaders(struct render_group *grp) {
  if (!shader_load_from_file(&grp->shader_program, "data/shaders/vertex.shader",
                             "data/shaders/fragment.shader")) {
    LOG_ERR("shader_load_from_file");
    abort();
  }
  LOG_INFO("Compiled shaders.");
}

inline void render_group_init_buffers(struct render_group *grp) {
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

inline void render_group_load_textures(struct render_group *grp,
                                       const FT_Face face) {
  if (!generate_texture_map(face, grp->glyph_textures)) {
    LOG_ERR("generate_texture_map");
    abort();
  }
}

inline void render_group_set_view(const struct render_group *grp,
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

inline void render_text(const struct render_group *grp, const size_t maxn,
                        const uint32_t *codepoitns, float x, float y,
                        float scale) {

  // NOTE: With the help of https://learnopengl.com/In-Practice/Text-Rendering
  // Set text color
  glUniform3f(glGetUniformLocation(grp->shader_program, "color"), 1.0f, 1.0f,
              1.0f);

  glActiveTexture(GL_TEXTURE0);
  glBindVertexArray(grp->VAO);

  int idx = 0;
  uint32_t codept;
  while ((codept = codepoitns[idx]) != 0 && idx < maxn) {

    // NOTE: Can only do ascii for now.
    if (codept >= 256) {
      idx++;
      continue;
    }

    struct glyph gp = grp->glyph_textures[(uint8_t)codept];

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
    idx++;
  }
  glBindVertexArray(0);
  glBindTexture(GL_TEXTURE_2D, 0);
}
