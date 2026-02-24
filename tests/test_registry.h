#ifndef TEST_REGISTRY_H
#define TEST_REGISTRY_H

typedef int callback_t(void);

struct test_registry_entry {
  const char *name;
  callback_t *test_p;
};

#endif
