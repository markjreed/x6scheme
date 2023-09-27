#include "debug.h"
#include <stdio.h>

char *levels[]={ "", " ", "  ", "   ", "    ", "     ", "      ", "       " };
void dump_ast(node_t *node, char level) {
  printf("%s%s", levels[level], node_types[node->type]);
  switch (node->type) {
    case nt_nil:     break;
    case nt_integer: printf(": %ld\n", node->value.integer); break;
    case nt_symbol:
      putchar(':');
      putchar(' ');
      if (node->value.symbol->needs_pipes) {
        char *s;
        putchar('|');
        for (s=node->value.symbol->string; *s; ++s) {
          if (*s == '|' || *s == '\\') 
            putchar('\\');
          putchar(0x80);
          putchar(*s);
        }
        putchar('|');
      } else {
        puts(node->value.symbol->string);
      }
      break;
    case nt_function: printf(": <%s>", node->value.function.name); break;
    case nt_pair: 
      printf("\n%s car: ", levels[level]);
      dump_ast(node->value.pair.car, level+1);
      printf("\n%s cdr: ", levels[level]);
      dump_ast(node->value.pair.cdr, level+1);
      break;

    default:
      printf("UNRECOGNIZED TYPE\n");
  }
}
