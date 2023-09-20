#include "lists.h"
#include "read.h"
#include <stdio.h>

int main() {
  char *test_cases[] = { "()", "(())", "(() foo)", "(foo () bar)", "" };
  char i;
  node_t *node;

  for (i=0; i<4; ++i) {
    printf("%d. Parsing: %s\n", i+1, test_cases[i]);
    init_parser(test_cases[i]);
    node = read_node();
    if (!node) {
      printf("Error: %d\n", parse_error());
    } else {
      printf("%s:", "Result"); print_node(node);
    }
    putchar('\n');
  }
  return 0;
}
