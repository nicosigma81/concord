#include <stdlib.h>
#include <string.h>

#include "test_registry.h"

#include "test_data_buffer.c"
#include "test_hash_table.c"

static const struct test_registry_entry test_registry[] = {
    {"test_hash_table", test_hash_table},
    {"test_data_buffer", test_data_buffer},
    {NULL, NULL},
};

int main(const int argc, const char *argv[]) {

  if (argc < 2) {
    exit(EXIT_FAILURE);
  }

  int idx = 0;
  const char *test_name = "";
  while ((test_name = test_registry[idx].name) != NULL) {
    if (strcmp(test_name, argv[1]) == 0) {
      return test_registry[idx].test_p();
    }
    idx++;
  }

  exit(EXIT_FAILURE);
}
