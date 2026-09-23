#ifndef GLYPH_H
#define GLYPH_H

#include <stdint.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include "util.h"

struct render_target {
  FT_Face face;
  uint32_t VAO;
  uint32_t VBO;
  uint32_t shader_program;
  float cell_wd;
  float cell_ht;
  uint32_t bg_texture_handle;
};

void GlyphCacheInit(uint32_t capacity, memory_arena_t *mem);
void GlyphCacheFree(memory_arena_t *mem);

double GlyphCacheGetHitRatio();

void RenderTargetInit(struct render_target *target, const FT_Face face,
                      memory_arena_t *mem);
void RenderSetOrthographicView(struct render_target *target,
                               const float screen_width,
                               const float screen_height);

void RenderBackground(const struct render_target *grp, const float x,
                      const float y, const color_rgb_t color);
uint32_t RenderGlyph(const struct render_target *grp, const uint32_t codept,
                     const float x, const float y, const color_rgb_t color);
void RenderText(const struct render_target *grp, const char *text,
                const float x, const float y, const color_rgb_t color);

#endif
