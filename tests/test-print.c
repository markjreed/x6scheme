#include <stdio.h>
#include <stdlib.h>
#include "symbol.h"
#include "lists.h"
void chomp(char *p) {
  while (*p) 
    p++;
  if (*--p == '\n')
    *p = '\0';
}

int main() {
  node_t *tests[4];
  char i, nt;

  nt = 0;
  tests[nt++] = make_integer_node(42);
  tests[nt++] = make_symbol_node("foo");
  tests[nt++] = cons(make_symbol_node("x"), make_symbol_node("y"));
  tests[nt++] = cons(make_integer_node(1), cons(make_integer_node(2), cons(make_integer_node(3), nil)));

  for (i=0; i<nt; ++i) {
    print_node(tests[i]);
  }
  return 0;
}
