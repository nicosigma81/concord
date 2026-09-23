#include <assert.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include <glad/gl.h>
// GLFW include after glad

#include "glyph.h"
#include "logging.h"
#include "shader_loader.h"
#include "util.h"

struct glyph {

  FT_Face face;

  uint32_t width;
  uint32_t height;
  int32_t bearing_x;
  int32_t bearing_y;
  uint32_t advance_x;

  uint32_t codept;
  uint32_t texture_handle;
};

struct glyph_cache_entry {

  struct glyph gp;

  uint32_t idx;
  struct glyph_cache_entry *next;
  struct glyph_cache_entry *prev;
};

struct glyph_cache {

  uint32_t capacity;

  uint32_t num_hits;
  uint32_t num_lookups;

  int table_bits;
  size_t table_size;
  struct glyph_cache_entry **table;

  uint32_t num_entries;
  struct glyph_cache_entry *list;
  struct glyph_cache_entry nil;

} g_lru_glyph_cache = {};

inline void glyph_cache_init(uint32_t capacity) {

  g_lru_glyph_cache.capacity = capacity;

  g_lru_glyph_cache.num_hits = 0;
  g_lru_glyph_cache.num_lookups = 0;

  size_t min_size = 2 * capacity;
  g_lru_glyph_cache.table_bits = 1;
  while (min_size >>= 1)
    ++g_lru_glyph_cache.table_bits;

  g_lru_glyph_cache.table_size = 1 << g_lru_glyph_cache.table_bits;
  assert(g_lru_glyph_cache.table_size > min_size);

  size_t table_bytes =
      g_lru_glyph_cache.table_size * sizeof(struct glyph_cache_entry *);
  g_lru_glyph_cache.table = malloc_chk(table_bytes);
  memset(g_lru_glyph_cache.table, 0, table_bytes);

  g_lru_glyph_cache.num_entries = 0;
  g_lru_glyph_cache.list =
      malloc_chk(capacity * sizeof(struct glyph_cache_entry));

  g_lru_glyph_cache.nil = (struct glyph_cache_entry){};
  g_lru_glyph_cache.nil.next = &g_lru_glyph_cache.nil;
  g_lru_glyph_cache.nil.prev = &g_lru_glyph_cache.nil;
}

inline void glyph_cache_free() {
  free(g_lru_glyph_cache.table);
  free(g_lru_glyph_cache.list);
}

inline double glyph_cache_get_hit_ratio() {

  if (g_lru_glyph_cache.num_lookups == 0)
    return 1;
  return (double)g_lru_glyph_cache.num_hits / g_lru_glyph_cache.num_lookups;
}

static inline uint32_t hash_codept(uint32_t key) {
  key ^= key >> (32 - g_lru_glyph_cache.table_bits);
  return (0x9e3779b9 * key) >> (32 - g_lru_glyph_cache.table_bits);
}

static inline int64_t table_get_slot(uint32_t key) {

  uint32_t slot = hash_codept(key) % g_lru_glyph_cache.table_size;
  struct glyph_cache_entry *node = g_lru_glyph_cache.table[slot];

  while (node != NULL) {

    if (node->gp.codept == key)
      break;

    if (slot + 1 >= g_lru_glyph_cache.table_size)
      return -1;

    node = g_lru_glyph_cache.table[++slot];
  }

  return slot;
}

static inline void table_remove(uint32_t key) {

  int64_t slot = table_get_slot(key);
  if (slot <= 0)
    return;

  while (1) {

    g_lru_glyph_cache.table[slot] = NULL;
    int64_t next_slot = slot;

    struct glyph_cache_entry *next_entry;
    int32_t prev_slot_probe, next_slot_probe;
    do {

      next_slot = (next_slot + 1) % g_lru_glyph_cache.table_size;
      next_entry = g_lru_glyph_cache.table[next_slot];
      if (next_entry == NULL)
        return;

      uint32_t next_slot_key = hash_codept(next_entry->gp.codept);
      prev_slot_probe = (slot - next_slot_key) % g_lru_glyph_cache.table_size;
      next_slot_probe =
          (next_slot - next_slot_key) % g_lru_glyph_cache.table_size;

    } while (prev_slot_probe >= next_slot_probe);

    g_lru_glyph_cache.table[slot] = next_entry;
    slot = next_slot;
  }
}

static inline void
glyph_cache_list_insert_after(struct glyph_cache_entry *node,
                              struct glyph_cache_entry *new_node) {

  new_node->next = node->next;
  node->next = new_node;

  new_node->prev = node;
  new_node->next->prev = new_node;
}

static inline void glyph_cache_list_remove(struct glyph_cache_entry *node) {

  node->prev->next = node->next;
  node->next->prev = node->prev;
}

static struct glyph *glyph_cache_get(uint32_t codept) {

  ++g_lru_glyph_cache.num_lookups;

  int64_t slot = table_get_slot(codept);
  if (slot < 0)
    return NULL;

  struct glyph_cache_entry *node = g_lru_glyph_cache.table[slot];
  if (node == NULL)
    return NULL;

  ++g_lru_glyph_cache.num_hits;

  glyph_cache_list_remove(node);
  glyph_cache_list_insert_after(&g_lru_glyph_cache.nil, node);

  return &node->gp;
}

static void glyph_cache_put(uint32_t codept, struct glyph *gp) {

  int64_t slot = table_get_slot(codept);
  if (slot < 0) {
    LOG_ERR("Glyph cache table size exceeded!\n");
    abort();
  }

  struct glyph_cache_entry *node = g_lru_glyph_cache.table[slot];

  if (node != NULL) {

    node->gp = *gp;
    glyph_cache_list_remove(node);
    glyph_cache_list_insert_after(&g_lru_glyph_cache.nil, node);

    return;
  }

  int next_idx = g_lru_glyph_cache.num_entries;
  if (g_lru_glyph_cache.num_entries >= g_lru_glyph_cache.capacity) {

    struct glyph_cache_entry *lru_node = g_lru_glyph_cache.nil.prev;
    next_idx = lru_node->idx;

    glyph_cache_list_remove(lru_node);
    table_remove(lru_node->gp.codept);

    --g_lru_glyph_cache.num_entries;
  }

  struct glyph_cache_entry *next_node = &g_lru_glyph_cache.list[next_idx];

  next_node->gp = *gp;
  next_node->idx = next_idx;

  glyph_cache_list_insert_after(&g_lru_glyph_cache.nil, next_node);

  slot = table_get_slot(codept);
  if (slot < 0) {
    LOG_ERR("Glyph cache table size exceeded!\n");
    abort();
  }

  g_lru_glyph_cache.table[slot] = next_node;

  ++g_lru_glyph_cache.num_entries;
}

static inline void bake_glyph_texture(uint32_t texture_handle, int width,
                                      int height, uint8_t *buffer) {

  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glBindTexture(GL_TEXTURE_2D, texture_handle);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, width, height, 0, GL_RED,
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

  // NOTE: We dont need kerning because we are only rendering monospaced font.
#if 0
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
#endif

  *gp = (struct glyph){
      .face = face,

      .width = face->glyph->bitmap.width,
      .height = face->glyph->bitmap.rows,
      .bearing_x = face->glyph->bitmap_left,
      .bearing_y = face->glyph->bitmap_top,
      .advance_x = advx,

      .codept = codept,
  };

  glGenTextures(1, &gp->texture_handle);
  bake_glyph_texture(gp->texture_handle, gp->width, gp->height,
                     face->glyph->bitmap.buffer);

  return 0;
}

static inline void fetch_glyph(struct glyph *gp, FT_Face face,
                               const uint32_t codept) {

  struct glyph *cached_gp = glyph_cache_get(codept);
  if (cached_gp == NULL) {

    *gp = (struct glyph){};
    if (rasterize_font_glyph(gp, NULL, face, codept) == -1) {
      LOG_ERR("Cannot rasterize glyph.\n");
    }

    glyph_cache_put(codept, gp);
    return;
  }

  *gp = *cached_gp;
}

inline void render_target_init(struct render_target *target,
                               const FT_Face face) {

  target->face = face;
  const int width = face->size->metrics.max_advance >> 6;
  const int height = face->size->metrics.height >> 6;
  target->cell_wd = (float)width;
  target->cell_ht = (float)height;

  // Generate a blank texture for filling background cells
  size_t tbuf_sz = width * height;
  uint8_t *tbuf = malloc_chk(tbuf_sz);
  memset(tbuf, 255, tbuf_sz);
  glGenTextures(1, &target->bg_texture_handle);
  bake_glyph_texture(target->bg_texture_handle, width, height, tbuf);
  free(tbuf);

  // Load shaders
  if (!shader_load_from_file(&target->shader_program, "shaders/vertex.glsl",
                             "shaders/fragment.glsl")) {
    LOG_ERR("shader_load_from_file");
    abort();
  }
  LOG_INFO("Compiled shaders.");

  // Initialize buffers
  glGenVertexArrays(1, &target->VAO);
  glGenBuffers(1, &target->VBO);
  glBindVertexArray(target->VAO);
  glBindBuffer(GL_ARRAY_BUFFER, target->VBO);

  glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 6 * 4, NULL, GL_DYNAMIC_DRAW);

  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)0);

  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindVertexArray(0);
  LOG_INFO("Set up buffers.");
}

inline void render_set_orthographic_view(struct render_target *target,
                                         const float screen_width,
                                         const float screen_height) {
  const float a = 2.0 / screen_width;
  const float b = 2.0 / screen_height;
  const float orth_proj[4 * 4] = {
      a,     0.0f,  0.0f, 0.0f, //
      0.0f,  b,     0.0f, 0.0f, //
      0.0f,  0.0f,  1.0f, 0.0f, //
      -1.0f, -1.0f, 0.0f, 1.0f  //
  };
  glUniformMatrix4fv(glGetUniformLocation(target->shader_program, "projection"),
                     1, GL_FALSE, orth_proj);
}

static inline void render_texture_quad(const struct render_target *target,
                                       const rect_t rect,
                                       const uint32_t texture_handle,
                                       const RGBd_t color) {
  // Create two triangles to render a rectangle bounding the bitmap
  float xp = rect.x;
  float yp = rect.y - rect.h;
  float backround_mesh[6][4] = {
      {xp, yp + rect.h, 0.0f, 0.0f}, {xp, yp, 0.0f, 1.0f},
      {xp + rect.w, yp, 1.0f, 1.0f}, {xp, yp + rect.h, 0.0f, 0.0f},
      {xp + rect.w, yp, 1.0f, 1.0f}, {xp + rect.w, yp + rect.h, 1.0f, 0.0f},
  };

  glUniform3f(glGetUniformLocation(target->shader_program, "color"), color.r,
              color.g, color.b);

  glActiveTexture(GL_TEXTURE0);
  glBindVertexArray(target->VAO);

  glBindTexture(GL_TEXTURE_2D, texture_handle);
  glBindBuffer(GL_ARRAY_BUFFER, target->VBO);
  glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(backround_mesh), backround_mesh);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glDrawArrays(GL_TRIANGLES, 0, 6);

  glBindVertexArray(0);
  glBindTexture(GL_TEXTURE_2D, 0);
}

inline void render_background(const struct render_target *target, const float x,
                              const float y, const RGBd_t color) {
  render_texture_quad(target,
                      (rect_t){
                          .x = x,
                          .y = y + (target->face->size->metrics.ascender >> 6),
                          .w = target->cell_wd,
                          .h = target->cell_ht,
                      },
                      target->bg_texture_handle, color);
}

inline uint32_t render_glyph(const struct render_target *target,
                             const uint32_t codept, const float x,
                             const float y, const RGBd_t color) {

  struct glyph gp;
  fetch_glyph(&gp, target->face, codept);
  render_texture_quad(target,
                      (rect_t){
                          .x = x + gp.bearing_x,
                          .y = y + gp.bearing_y,
                          .w = gp.width,
                          .h = gp.height,
                      },
                      gp.texture_handle, color);
  return gp.advance_x;
}

inline void render_text(const struct render_target *grp, const char *text,
                        float x, const float y, const RGBd_t color) {
  int len = strlen(text);
  for (int i = 0; i < len; i++) {
    uint32_t advance = render_glyph(grp, text[i], x, y, color);
    x += (advance >> 6);
  }
}
