#include "nonstdio.h"
#include <stdlib.h>

void panic(char *message) {
  putstr("PANIC: ");
  putstr(message);
  chrout('\n');
  exit(1);
}
