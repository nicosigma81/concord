#include <assert.h>
#include <stdio.h>
#include <unistd.h>

#include "input_buffer.h"
#include "test_registry.h"

callback_t test_data_buffer;
int test_data_buffer() {

  char ch = '0';
  char expected;

  struct data_buffer dbuf;
  data_buffer_init(&dbuf, 20);

  while (ch < 'z' + 1) {
    data_buffer_put(&dbuf, ch);
    ch += 1;
  }

  for (int i = -7; i < 23; i++) {
    expected = ('z' + 1) - (dbuf.size - 1) + ((dbuf.size + i) % dbuf.size);
    if (data_buffer_peek(&dbuf, i, &ch)) {
      printf("peek - expected %c, got %c\n", expected, ch);
      assert(ch == expected);
    }
  }

  expected = 'z' - dbuf.size + 2;
  while (data_buffer_get(&dbuf, &ch) == 1) {
    printf("get - expected %c, got %c\n", expected, ch);
    assert(ch == expected);
    expected++;
  }

  data_buffer_free(&dbuf);
  return 0;
}
