#ifndef GLYPH_H
#define GLYPH_H

#include <stdint.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include "base.h"

struct render_group {
  FT_Face face;
  uint32_t VAO;
  uint32_t VBO;
  uint32_t shader_program;
};

void glyph_cache_init();
void glyph_cache_free();

void render_group_init_shaders(struct render_group *grp);
void render_group_init_buffers(struct render_group *grp);
void render_group_load_textures(struct render_group *grp, const FT_Face face);
void render_group_set_view(const struct render_group *grp, const double w,
                           const double h);

void render_glyph(const struct render_group *grp, const uint32_t codept,
                  float *x, float *y, float scale);

#endif
