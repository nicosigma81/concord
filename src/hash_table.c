#include <string.h>

#include "hash_table.h"
#include "util.h"

#define HASH_TABLE_MIN_SIZE_EXP 16
#define HASH_TABLE_MAX_SIZE_EXP 19

#define HASH_TABLE_MIN_LOAD 0.12
#define HASH_TABLE_MAX_LOAD 0.5

// Fibonacci hash
static inline uint32_t hash_uint32(uint32_t key, const int size_exp) {
  key ^= key >> (32 - size_exp);
  return (0x9e3779b9 * key) >> (32 - size_exp);
}

static inline void _ht_init(struct uint32_hash_table *ht, const int size_exp) {
  int64_t size = 1 << size_exp;
  int64_t table_size_bytes = size * sizeof(struct table_entry);
  if (size > table_size_bytes) {
    abort();
  }
  ht->num_elems = 0;
  ht->table_size = size;
  ht->table_size_exp = size_exp;
  ht->table = malloc_chk(table_size_bytes);
  memset(ht->table, 0, table_size_bytes);
}

inline void ht_init(struct uint32_hash_table *ht) { _ht_init(ht, 16); }

inline void ht_free(struct uint32_hash_table *ht) { free(ht->table); }

static inline int _ht_linear_probe(const struct uint32_hash_table *ht,
                                   const uint32_t key, uint32_t *idx) {
  while (*idx < ht->table_size && ht->table[*idx].occupied) {
    if (ht->table[*idx].key == key) {
      return 1;
    }
    (*idx)++;
  }
  return 0;
}

static inline int _ht_set(struct uint32_hash_table *ht, const uint32_t key,
                          const uint32_t val) {

  uint32_t idx = hash_uint32(key, ht->table_size_exp);
  int found = _ht_linear_probe(ht, key, &idx);

  if (idx >= ht->table_size) {
    // We ran out of space...
    return -1;
  }

  if (found || !ht->table[idx].occupied) {
    ht->table[idx].occupied = 1;
    ht->table[idx].key = key;
    ht->table[idx].val = val;
    ht->num_elems++;
    return 0;
  }

  return -1;
}

static inline void _ht_rehash(struct uint32_hash_table *ht,
                              const int new_size_exp) {

  struct uint32_hash_table new_table;
  _ht_init(&new_table, new_size_exp);
  for (int i = 0; i < ht->table_size; i++) {
    if (ht->table[i].occupied) {
      _ht_set(&new_table, ht->table[i].key, ht->table[i].val);
    }
  }
  ht_free(ht);
  *ht = new_table;
}

inline int ht_set(struct uint32_hash_table *ht, const uint32_t key,
                  const uint32_t val) {

  if (HASH_TABLE_MAX_LOAD * ht->table_size < ht->num_elems &&
      ht->table_size_exp != HASH_TABLE_MAX_SIZE_EXP) {
    int newexp = ht->table_size_exp + 1;
    if (newexp > HASH_TABLE_MAX_SIZE_EXP) {
      newexp = HASH_TABLE_MAX_SIZE_EXP;
    }
    _ht_rehash(ht, newexp);
  }

  if (HASH_TABLE_MIN_LOAD * ht->table_size > ht->num_elems &&
      ht->table_size_exp != HASH_TABLE_MIN_SIZE_EXP) {
    uint32_t newexp = ht->table_size_exp - 1;
    if (newexp < HASH_TABLE_MIN_SIZE_EXP) {
      newexp = HASH_TABLE_MIN_SIZE_EXP;
    }
    _ht_rehash(ht, newexp);
  }

  if (_ht_set(ht, key, val) == -1) {
    if (ht->table_size_exp != HASH_TABLE_MAX_SIZE_EXP) {
      uint32_t newexp = ht->table_size + 1;
      if (newexp > HASH_TABLE_MAX_SIZE_EXP) {
        newexp = HASH_TABLE_MAX_SIZE_EXP;
      }
      _ht_rehash(ht, newexp);
      return _ht_set(ht, key, val);
    }
  }
  return 0;
}

inline uint32_t ht_get(const struct uint32_hash_table *ht, const uint32_t key,
                       int *found) {

  uint32_t idx = hash_uint32(key, ht->table_size_exp);
  int found_exact_match = _ht_linear_probe(ht, key, &idx);

  if (found_exact_match) {
    *found = 1;
    return ht->table[idx].val;
  }

  *found = 0;
  return 0;
}

inline int ht_remove(struct uint32_hash_table *ht, const uint32_t key) {

  uint32_t idx = hash_uint32(key, ht->table_size_exp);
  int found_exact_match = _ht_linear_probe(ht, key, &idx);
  if (found_exact_match) {
    ht->table[idx].occupied = 0;
    ht->num_elems--;
    return 0;
  }
  return -1;
}
