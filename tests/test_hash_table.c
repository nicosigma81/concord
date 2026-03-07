#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "hash_table.h"
#include "test_registry.h"

callback_t test_hash_table;
int test_hash_table() {

  struct uint32_hash_table ht;
  ht_init(&ht);
  printf("Hash table initialized with %d slots.\n", ht.table_size);

  // NOTE: This number forces a table rehash, assuming we start at the minimum
  // table size of 2^16
  const uint32_t num_pairs = 60000;

  uint32_t keys[num_pairs];
  uint32_t vals[num_pairs];
  for (int i = 0; i < num_pairs; i++) {

    // Generate a random key-value pair
    keys[i] = lrand48();
    vals[i] = keys[i];

    int status = ht_set(&ht, keys[i], vals[i]);
    if (status == -1) {
      fprintf(stderr, "Could not set %dth key %d\n", i, keys[i]);
      exit(EXIT_FAILURE);
    }
  }

  for (int i = 0; i < num_pairs; i++) {

    // NOTE: Part of the reason the test takes so long is because we are
    // doing an O(n^2) check to determine which value should actually end up
    // being in the hash table at a particular key.
    //
    // Specifically, if there are duplicate keys that were randomly generated,
    // the correct behavior is to overwrite the previous value at that key,
    // and so we have to check entries against the last value inserted into
    // the table.
    //
    // This is to say that the test time does not reflect the average
    // performance.

    // Ensure we are checkinig against the last value the key was set to
    uint32_t val = vals[i];
    for (int j = i; j < num_pairs; j++) {
      if (keys[j] == keys[i]) {
        val = vals[j];
      }
    }

    int found;
    uint32_t resl = ht_get(&ht, keys[i], &found);
    if (!found) {
      fprintf(stderr, "Could not find %dth key %d\n", i, keys[i]);
      exit(EXIT_FAILURE);
    }
    if (resl != val) {
      fprintf(stderr,
              "%dth key %d found with incorrect value %d (expected %d)\n", i,
              keys[i], resl, val);
      exit(EXIT_FAILURE);
    }
  }
  printf("%d entries in %d slots.\n", ht.num_elems, ht.table_size);

  for (int i = 0; i < num_pairs; i++) {
    ht_remove(&ht, keys[i]);
    int found;
    ht_get(&ht, keys[i], &found);
    if (found) {
      fprintf(stderr, "%dth key %d found after removal\n", i, keys[i]);
      exit(EXIT_FAILURE);
    }
  }

  return 0;
}
