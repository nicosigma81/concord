#ifndef GLYPH_H
#define GLYPH_H

#include <stdint.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include "base.h"

struct glyph {
  uint32_t width;
  uint32_t height;
  int32_t bearing_x;
  int32_t bearing_y;
  uint32_t advance_x;
  uint32_t texture_id;
};

struct render_group {
  uint32_t VAO;
  uint32_t VBO;
  uint32_t shader_program;
  struct glyph glyph_textures[256];
};

void render_group_init_shaders(struct render_group *grp);
void render_group_init_buffers(struct render_group *grp);
void render_group_load_textures(struct render_group *grp, const FT_Face face);
void render_group_set_view(const struct render_group *grp, const double w,
                           const double h);

void render_text(const struct render_group *grp, const size_t len,
                 const uint32_t *codepoitns, float x, float y, float scale);

#endif
