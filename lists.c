#include "lists.h"
#include <stdio.h>
#include <stdlib.h>
static node_t nil_node = { nt_nil };
node_t *const nil = &nil_node;

node_t *cons(node_t *const car_value, node_t *const cdr_value) {
  node_t *node = (node_t *)malloc(sizeof(node_t));
  node->type = nt_pair;
  node->value.pair.car = car_value;
  node->value.pair.cdr = cdr_value;
  return node;
}

void pnhelper(node_t *head, char level) {
  node_t *p = head;
  char new_tail = 0;

  if (!head)
    return;

  switch (head->type) {
    case nt_nil:
      if (0 == level) 
        printf("nil");
        return;

    case nt_integer:
      printf("%ld", head->value.integer);
      return;

    case nt_symbol:
      printf("%s", head->value.symbol->string);
      return;

    case nt_function:
      putchar('<');
      if (head->value.function.is_native)
        printf("system ");
      printf("function %s>", head->value.function.name->string);
      return;

    case nt_pair:
      if (0 == level)
        putchar('(');
      pnhelper(car(head), 0);
      if (!nilp(cdr(head))) {
        putchar(' ');
        if (cdr(head)->type != nt_pair) {
          putchar('.');
          putchar(' ');
        }
        pnhelper(cdr(head), level+1);
      }
      if (0 == level)
        putchar(')');
      return;
  }
}

void print_node(node_t *head) {
  pnhelper(head, 0);
  putchar('\n');
}

// true if head is a proper list
char listp(node_t *head) {
  while (!nilp(head)) {
    if (head->type != nt_pair)
      return 0;
    head = cdr(head);
  }
  return 1;
}
