#include "eval.h"
#include "fp.h"
#include "heap.h"
#include "lists.h"
#include "nonstdio.h"
#include "types.h"
/* static locals avoid cc65's slow software-stack addressing; only valid for
   non-recursive functions, so pnhelper (recursive) is excluded below. */
#pragma static-locals(on)
static node_t nil_node = {nt_nil};
node_t *const nil = &nil_node;

/* The "unspecified" value: returned by display, write-char, newline and
   void, and not printed by the REPL. Like nil it is a single static node,
   not in the heap, so the GC must never mark it (see mark_reachable). It
   counts as true in if, and prints as #<void> if it appears in a list. */
static node_t unspecified_node = {nt_unspecified};
node_t *const unspecified = &unspecified_node;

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
  
/* 1 = print symbols so the reader can read them back (|...| quoting for
   names that need it, verbatim-mode prefix on each character); 0 = print
   the raw name, for display. Only display_node() clears it. */
static char print_escaped = 1;

#pragma static-locals(off)
void pnhelper(node_t *head, char level) {
  char *s;

  if (!head)
    return;

  switch (head->type) {
  case nt_nil:
    if (0 == level)
      putstr("nil");
    return;

  case nt_integer:
    putint(head->value.integer);
    return;
  case nt_float: {
    unsigned char m[FP_SIZE];
    float_bytes(head, m);
    fp_load(m);
    putstr((char *)fp_text());     /* FOUT's format */
    return;
  }

  case nt_symbol:
    if (print_escaped && sym_needs_pipes(sym_of(head))) {
      chrout('|');
      for (s=sym_name(head); *s; ++s) {
        if (*s == '|' || *s == '\\') 
          chrout('\\');
        chrout(0x80);
        chrout(*s);
      }
      chrout('|');
    } else {
      putstr(sym_name(head));
    }
    return;

  case nt_unspecified:
    putstr("#<void>");
    return;

  case nt_builtin:
    putstr("<system function>");
    return;

  case nt_closure:
    putstr("<function>");
    return;
  case nt_macro:
    putstr("<macro>");
    return;

  case nt_pair:
    /* A loop over the elements; only a nested list recurses. (It used to
       recurse for each cdr too, so a long list overflowed the stack.) A
       list nested too deep to print safely prints as "...". */
    if (stack_low()) {
      putstr("...");
      return;
    }
    chrout('(');
    for (;;) {
      pnhelper(car(head), 0);
      head = cdr(head);
      if (nilp(head))
        break;
      chrout(' ');
      if (head->type != nt_pair) {     /* a dotted tail */
        chrout('.');
        chrout(' ');
        pnhelper(head, 0);
        break;
      }
    }
    chrout(')');
    return;
  }
}

void print_node(node_t *head) {
  pnhelper(head, 0);
  chrout('\n');
}

/* Print for humans: like print_node but no trailing newline, and symbols
   appear as their raw names, so (display '|Hello, World!|) prints exactly
   that text and control characters in a name take effect. */
void display_node(node_t *head) {
  print_escaped = 0;
  pnhelper(head, 0);
  print_escaped = 1;
}

#pragma static-locals(on)
// true if head is a proper list
char listp(node_t *head) {
  while (!nilp(head)) {
    if (head->type != nt_pair)
      return 0;
    head = cdr(head);
  }
  return 1;
}
