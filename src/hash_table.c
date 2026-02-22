#include <string.h>

#include "hash_table.h"
#include "util.h"

// FIXME: THIS IMPLEMENTATION IS TEMPORARY
// Purpose is for testing, with one-byte codepoints only.
inline void ht_init(struct uint32_hash_table *ht) {
  ht->num_elems = 0;
  ht->table_size = 256;
  ht->table = malloc_chk(256 * sizeof(uint32_t));
  memset(ht->table, -1, 256 * sizeof(uint32_t));
}

inline void ht_free(struct uint32_hash_table *ht) { free(ht->table); }

inline void ht_set(struct uint32_hash_table *ht, uint32_t key, uint32_t val) {
  ht->table[key] = val;
}

inline uint32_t ht_get(struct uint32_hash_table *ht, uint32_t key,
                       int *was_occupied) {
  if (was_occupied != NULL) {
    *was_occupied = (ht->table[key] != -1);
  }
  return ht->table[key];
}
