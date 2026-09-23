#ifndef GLYPH_H
#define GLYPH_H

#include <stdint.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include "base.h"

struct render_target {
  FT_Face face;
  uint32_t VAO;
  uint32_t VBO;
  uint32_t shader_program;
  float cell_wd;
  float cell_ht;
  uint32_t bg_texture_handle;
};

void glyph_cache_init(uint32_t capacity);
void glyph_cache_free();

double glyph_cache_get_hit_ratio();

void render_target_init(struct render_target *target, const FT_Face face);
void render_set_orthographic_view(struct render_target *target,
                                  const float screen_width,
                                  const float screen_height);

void render_background(const struct render_target *grp, const float x,
                       const float y, const RGBd_t color);
uint32_t render_glyph(const struct render_target *grp, const uint32_t codept,
                      const float x, const float y, const RGBd_t color);
void render_text(const struct render_target *grp, const char *text,
                 const float x, const float y, const RGBd_t color);

#endif
