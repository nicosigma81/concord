#include <stdlib.h>
#include <string.h>

#include "test_registry.h"

static const struct test_registry_entry test_registry[] = {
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
