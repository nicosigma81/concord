#include <ft2build.h>
#include FT_FREETYPE_H

#include <glad/gl.h>
// GLFW include after glad
#include <GLFW/glfw3.h>

#include "glyph.h"
#include "hash_table.h"
#include "logging.h"
#include "shader_loader.h"
#include "util.h"

struct glyph {
  uint32_t width;
  uint32_t height;
  int32_t bearing_x;
  int32_t bearing_y;
  uint32_t advance_x;
  uint32_t texture_id;
  uint32_t codept;
  uint32_t idx;
  uint32_t next_idx;
  uint32_t prev_idx;
};

static inline void bake_glyph_texture(uint32_t *texture, uint32_t width,
                                      uint32_t rows, uint8_t *buffer) {
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glBindTexture(GL_TEXTURE_2D, *texture);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, width, rows, 0, GL_RED,
               GL_UNSIGNED_BYTE, buffer);

  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

static int rasterize_font_glyph(struct glyph *gp, FT_UInt *prev_glyph,
                                const FT_Face face, const uint32_t codept) {

  FT_UInt glyph_id = FT_Get_Char_Index(face, codept);
  int err = FT_Load_Glyph(face, glyph_id, FT_LOAD_RENDER);
  if (err) {
    LOG_MESSAGE(LOG_ERROR, "FT_Load_Glyph cannot load character U'%x'", codept);
    return -1;
  }

  uint32_t advx = face->glyph->advance.x;
  if (prev_glyph != NULL) {
    if (FT_HAS_KERNING(face) && *prev_glyph && glyph_id) {
      FT_Vector delta;
      err = FT_Get_Kerning(face, *prev_glyph, glyph_id, FT_KERNING_DEFAULT,
                           &delta);
      if (err) {
        LOG_MESSAGE(LOG_ERROR,
                    "FT_GetKerning cannot read kerning table for U'%x'.",
                    codept);
        return -1;
      }
      advx += (delta.x >> 6);
    }
    *prev_glyph = glyph_id;
  }

  *gp = (struct glyph){
      .width = face->glyph->bitmap.width,
      .height = face->glyph->bitmap.rows,
      .bearing_x = face->glyph->bitmap_left,
      .bearing_y = face->glyph->bitmap_top,
      .advance_x = advx,
      .codept = codept,
  };

  glGenTextures(1, &gp->texture_id);
  bake_glyph_texture(&gp->texture_id, face->glyph->bitmap.width,
                     face->glyph->bitmap.rows, face->glyph->bitmap.buffer);
  return 0;
}

#define GLYPH_CACHE_SIZE 1024
struct glyph_cache {
  uint32_t len;
  uint32_t head;
  uint32_t tail;
  struct glyph cache[GLYPH_CACHE_SIZE];
  struct uint32_hash_table *glyph_table;
};

static struct glyph_cache g_lru_glyph_cache = {0};

inline void glyph_cache_init() {
  g_lru_glyph_cache.len = 0;
  g_lru_glyph_cache.head = -1;
  g_lru_glyph_cache.tail = -1;

  g_lru_glyph_cache.glyph_table = malloc_chk(sizeof(struct uint32_hash_table));
  ht_init(g_lru_glyph_cache.glyph_table);
}

inline void glyph_cache_free() {
  ht_free(g_lru_glyph_cache.glyph_table);
  free(g_lru_glyph_cache.glyph_table);
}

static inline struct glyph *_glyph_cache_get_head() {
  return &g_lru_glyph_cache.cache[g_lru_glyph_cache.head];
}

static inline struct glyph *_glyph_cache_get_tail() {
  return &g_lru_glyph_cache.cache[g_lru_glyph_cache.tail];
}

static inline uint32_t _glyph_cache_get_next(const uint32_t idx) {
  return g_lru_glyph_cache.cache[idx].next_idx;
}

static inline uint32_t _glyph_cache_get_prev(const uint32_t idx) {
  return g_lru_glyph_cache.cache[idx].prev_idx;
}

static inline void _glyph_cache_set_next(const uint32_t idx,
                                         const uint32_t val) {
  g_lru_glyph_cache.cache[idx].next_idx = val;
}

static inline void _glyph_cache_set_prev(const uint32_t idx,
                                         const uint32_t val) {
  g_lru_glyph_cache.cache[idx].prev_idx = val;
}

static inline void _glyph_append_head(struct glyph *node) {

  node->prev_idx = -1;
  if (g_lru_glyph_cache.head == -1) {
    g_lru_glyph_cache.head = node->idx;
    g_lru_glyph_cache.tail = node->idx;
    node->next_idx = -1;
    return;
  }

  node->next_idx = g_lru_glyph_cache.head;
  _glyph_cache_set_prev(g_lru_glyph_cache.head, node->idx);
  g_lru_glyph_cache.head = node->idx;

  if (g_lru_glyph_cache.tail == node->next_idx) {
    _glyph_cache_set_prev(g_lru_glyph_cache.tail, node->idx);
  }
}

static inline void _glyph_remove(struct glyph *node) {
  uint32_t gp_prev = node->prev_idx;
  if (node->prev_idx != -1) {
    _glyph_cache_set_next(node->prev_idx, node->next_idx);
  }
  if (node->next_idx != -1) {
    _glyph_cache_set_prev(node->next_idx, gp_prev);
  }
}

static inline void glyph_cache_insert(const uint32_t codept,
                                      struct glyph *node) {
  if (g_lru_glyph_cache.len < GLYPH_CACHE_SIZE - 1) {

    g_lru_glyph_cache.cache[g_lru_glyph_cache.len] = *node;
    node->idx = g_lru_glyph_cache.len;

    _glyph_append_head(node);
    if (ht_set(g_lru_glyph_cache.glyph_table, codept, node->idx) == -1) {
      LOG_ERR("Cannot insert glyph into table.\n");
    }
    g_lru_glyph_cache.len++;
    return;
  }

  // If there is no space, we must evict the least recently used element
  LOG_DBG("Evicting LRU glyph...");
  struct glyph tail = *_glyph_cache_get_tail();
  *_glyph_cache_get_tail() = *node;

  node->idx = tail.idx;
  _glyph_append_head(node);

  _glyph_cache_set_next(tail.prev_idx, -1);
  g_lru_glyph_cache.tail = tail.prev_idx;

  if (ht_set(g_lru_glyph_cache.glyph_table, codept, node->idx) == -1) {
    LOG_ERR("Cannot insert glyph into table.\n");
  }

  glDeleteTextures(1, &tail.texture_id);
}

static inline int glyph_cache_get(struct glyph *gp, const FT_Face face,
                                  const uint32_t codept) {
  int found = 0;
  uint32_t idx = ht_get(g_lru_glyph_cache.glyph_table, codept, &found);
  if (!found || g_lru_glyph_cache.cache[idx].codept != codept) {
    return -1;
  }

  *gp = g_lru_glyph_cache.cache[idx];
  if (gp != _glyph_cache_get_head()) {
    _glyph_remove(gp);
    _glyph_append_head(gp);
  }
  return 0;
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

inline void render_group_init_font(struct render_group *grp,
                                   const FT_Face face) {
  grp->face = face;
  const int width = face->size->metrics.max_advance >> 6;
  const int height = face->size->metrics.height >> 6;
  grp->wd = (float)width;
  grp->ht = (float)height;

  size_t tbuf_sz = width * height;
  uint8_t *tbuf = malloc_chk(tbuf_sz);
  memset(tbuf, 255, tbuf_sz);
  glGenTextures(1, &grp->blank_texture);
  bake_glyph_texture(&grp->blank_texture, width, height, tbuf);
  free(tbuf);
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

inline void render_background(const struct render_group *grp, const float x,
                              const float y, const float_rgb_t color) {
  // ----- Render background -----
  float xp = x;
  float yp = y - (grp->ht - (grp->face->size->metrics.ascender >> 6));
  float backround_mesh[6][4] = {
      {xp, yp + grp->ht, 0.0f, 0.0f},           //
      {xp, yp, 0.0f, 1.0f},                     //
      {xp + grp->wd, yp, 1.0f, 1.0f},           //
      {xp, yp + grp->ht, 0.0f, 0.0f},           //
      {xp + grp->wd, yp, 1.0f, 1.0f},           //
      {xp + grp->wd, yp + grp->ht, 1.0f, 0.0f}, //
  };

  glUniform3f(glGetUniformLocation(grp->shader_program, "color"), color.r,
              color.g, color.b);
  glBindTexture(GL_TEXTURE_2D, grp->blank_texture);
  glBindBuffer(GL_ARRAY_BUFFER, grp->VBO);
  glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(backround_mesh), backround_mesh);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glDrawArrays(GL_TRIANGLES, 0, 6);
}

inline void render_glyph(const struct render_group *grp, const uint32_t codept,
                         const float x, const float y,
                         const float_rgb_t color) {

  // NOTE: With the help of https://learnopengl.com/In-Practice/Text-Rendering

  // NOTE: Can only do ascii for now.
#ifdef _GLYPH_LIMIT_ASCII
  if (codept >= 256) {
    LOG_MESSAGE(LOG_WARNING,
                "Glyph U'%x' cannot be rendered. Input is temporarily "
                "restricted to 8 bits for testing.",
                codept);
    return;
  }
#endif

  struct glyph gp;
#if 1
  if (glyph_cache_get(&gp, grp->face, codept) == -1) {
    if (rasterize_font_glyph(&gp, NULL, grp->face, codept) == -1) {
      // err
    }
    glyph_cache_insert(codept, &gp);
  }
#else
  _get_glyph_from_codepoint(&gp, NULL, 0, grp->face, codept);
#endif

  // ----- Render glyph -----
  // Create two triangles to render a rectangle bounding the bitmap
  float wd = gp.width;
  float ht = gp.height;
  float xp = x + gp.bearing_x;
  float yp = y - (ht - gp.bearing_y);
  float glyph_mesh[6][4] = {
      {xp, yp + ht, 0.0f, 0.0f},      //
      {xp, yp, 0.0f, 1.0f},           //
      {xp + wd, yp, 1.0f, 1.0f},      //
      {xp, yp + ht, 0.0f, 0.0f},      //
      {xp + wd, yp, 1.0f, 1.0f},      //
      {xp + wd, yp + ht, 1.0f, 0.0f}, //
  };

  // Set text color
  glUniform3f(glGetUniformLocation(grp->shader_program, "color"), color.r,
              color.g, color.b);
  glBindTexture(GL_TEXTURE_2D, gp.texture_id);
  glBindBuffer(GL_ARRAY_BUFFER, grp->VBO);
  glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(glyph_mesh), glyph_mesh);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glDrawArrays(GL_TRIANGLES, 0, 6);

  // *x += (gp.advance_x >> 6) * scale;
}

inline void render_text(const struct render_group *grp, const char *text,
                        float x, const float y, const float scale,
                        const float_rgb_t color) {

  // NOTE: With the help of https://learnopengl.com/In-Practice/Text-Rendering

  int len = strlen(text);
  for (int i = 0; i < len; i++) {

    struct glyph gp;
    if (glyph_cache_get(&gp, grp->face, text[i]) == -1) {
      if (rasterize_font_glyph(&gp, NULL, grp->face, text[i]) == -1) {
        // err
      }
      glyph_cache_insert(text[i], &gp);
    }

    // ----- Render glyph -----
    // Create two triangles to render a rectangle bounding the bitmap
    float wd = gp.width * scale;
    float ht = gp.height * scale;
    float xp = x + gp.bearing_x * scale;
    float yp = y - (ht - gp.bearing_y) * scale;
    float glyph_mesh[6][4] = {
        {xp, yp + ht, 0.0f, 0.0f},      //
        {xp, yp, 0.0f, 1.0f},           //
        {xp + wd, yp, 1.0f, 1.0f},      //
        {xp, yp + ht, 0.0f, 0.0f},      //
        {xp + wd, yp, 1.0f, 1.0f},      //
        {xp + wd, yp + ht, 1.0f, 0.0f}, //
    };

    // Set text color
    glUniform3f(glGetUniformLocation(grp->shader_program, "color"), color.r,
                color.g, color.b);
    glBindTexture(GL_TEXTURE_2D, gp.texture_id);
    glBindBuffer(GL_ARRAY_BUFFER, grp->VBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(glyph_mesh), glyph_mesh);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDrawArrays(GL_TRIANGLES, 0, 6);

    x += (gp.advance_x >> 6) * scale;
  }
}
