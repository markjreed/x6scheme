#include "lists.h"
#include "read.h"
#include <stdio.h>

int main() {
  char *test_cases[] = { "foo", "(foo)", "(foo bar)", "(+ 4 (* 2 19))", "()", "nil", (char *)0 };
  char i;
  node_t *node;

  for (i=0; test_cases[i]; ++i) {
    printf("Parsing: %s\n", test_cases[i]);
    init_parser(test_cases[i]);
    node = read_node();
    if (!node) {
      printf("Error: %d\n", parse_error());
    } else {
      print_node(node);
    }
  }
  return 0;
}
