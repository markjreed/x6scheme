#include "heap.h"
#include "lists.h"
#include "nonstdio.h"
#include "types.h"
#include <stdlib.h>
static node_t nil_node = {nt_nil};
node_t *const nil = &nil_node;

node_t *cons(node_t *const car_value, node_t *const cdr_value) {
  node_t *node = make_node(nt_pair);
  node->value.pair.car = car_value;
  node->value.pair.cdr = cdr_value;
  return node;
}

int length(node_t *head) {
  int count = 0;
  for (count=0; pairp(head) && !nilp(head); count++, head=cdr(head))
    ;
  return count;
}
  
void pnhelper(node_t *head, char level) {
  node_t *p = head;
  char new_tail = 0;
  char *s;

  if (!head)
    return;

  switch (head->type) {
  case nt_nil:
    if (0 == level)
      putstr("nil");
    return;

  case nt_integer:
    putlong(head->value.integer);
    return;

  case nt_symbol:
    if (head->value.symbol->needs_pipes) {
      chrout('|');
      for (s=head->value.symbol->string; *s; ++s) {
        if (*s == '|' || *s == '\\') 
          chrout('\\');
        chrout(0x80);
        chrout(*s);
      }
      chrout('|');
    } else {
      putstr(head->value.symbol->string);
    }
    return;

  case nt_function:
    chrout('<');
    if (head->value.function.is_native)
      putstr("system ");
    putstr("function ");
    putstr(head->value.function.name->string);
    chrout('>');
    return;

  case nt_pair:
    if (0 == level)
      chrout('(');
    pnhelper(car(head), 0);
    if (!nilp(cdr(head))) {
      chrout(' ');
      if (cdr(head)->type != nt_pair) {
        chrout('.');
        chrout(' ');
      }
      pnhelper(cdr(head), level + 1);
    }
    if (0 == level)
      chrout(')');
    return;
  }
}

void print_node(node_t *head) {
  pnhelper(head, 0);
  chrout('\n');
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
