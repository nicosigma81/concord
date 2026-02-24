#ifndef HASH_TABLE_H
#define HASH_TABLE_H

#include <stdint.h>
#include <stdlib.h>

struct table_entry {
  uint8_t occupied;
  uint32_t key;
  uint32_t val;
};

struct uint32_hash_table {
  uint32_t num_elems;
  uint32_t table_size;
  int table_size_exp;
  struct table_entry *table;
};

void ht_init(struct uint32_hash_table *ht);
void ht_free(struct uint32_hash_table *ht);

int ht_set(struct uint32_hash_table *ht, const uint32_t key,
           const uint32_t val);
uint32_t ht_get(const struct uint32_hash_table *ht, const uint32_t key,
                int *found);
int ht_remove(struct uint32_hash_table *ht, const uint32_t key);

#endif
