#ifndef HASH_TABLE_H
#define HASH_TABLE_H

#include <stdint.h>
#include <stdlib.h>

#define GLYPH_TABLE_MIN_SIZE 65536
#define GLYPH_TABLE_MAX_SIZE 524287
struct uint32_hash_table {
  uint32_t num_elems;
  size_t table_size;
  uint32_t *table;
};

void ht_init(struct uint32_hash_table *ht);
void ht_free(struct uint32_hash_table *ht);

void ht_set(struct uint32_hash_table *ht, uint32_t key, uint32_t val);
uint32_t ht_get(struct uint32_hash_table *ht, uint32_t key, int *was_occupied);

#endif
