#include "nonstdio.h"

int main() {
  char buffer[81];
  init_io();
  putlong(-123L);
  chrout('\n');
  putstr("Enter a line:");
  getline(buffer, 80);
  putstr("You entered \"");
  putstr(buffer);
  chrout('"');
  chrout('\n');
  return 0;
}
