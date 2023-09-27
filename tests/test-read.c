#include "debug.h"
#include "lists.h"
#include "read.h"
#include <stdio.h>

int main() {
  signed char i = 0;
  char *test_cases[] = { (i++, "((lambda (x) (* x x)) 3)"), (i++,"(foo () bar)"), (i++,"(() bar)") };
  node_t *node;

  while (--i >= 0) {
    printf("%d. Parsing: %s\n", i+1, test_cases[i]);
    init_parser(test_cases[i]);
    node = read_node();
    if (!node) {
      printf("Error: %d\n", parse_error());
    } else {
      printf("%s:", "Result"); dump_ast(node,0);
    }
    putchar('\n');
  }
  return 0;
}
