#include "debug.h"
#include <stdarg.h>
#include <stdio.h>

#define DEBUG_BUFSIZE 256
#define DEBUG_PORT 0x9fbb

static char _debug_buffer[DEBUG_BUFSIZE];

void debug_putc(char ch) {
  *(char *)DEBUG_PORT = ch;
  if (ch == 13)
    *(char *)DEBUG_PORT = 10;
}

void debug_puts(char *s) {
  while (*s)
    debug_putc(*s++);
}

void debug_printf(char *fmt, ...) {
  va_list args;
  va_start(args, fmt);
  vsnprintf(_debug_buffer, DEBUG_BUFSIZE, fmt, args);
  debug_puts(_debug_buffer);
}


// char *levels[]={ "", " ", "  ", "   ", "    ", "     ", "      ", "       " };
// void dump_ast(node_t *node, char level) {
//   printf("%s%s", levels[level], node_types[node->type]);
//   switch (node->type) {
//     case nt_nil:     break;
//     case nt_integer: printf(": %ld\n", node->value.integer); break;
//     case nt_symbol:
//       putchar(':');
//       putchar(' ');
//       if (node->value.symbol->needs_pipes) {
//         char *s;
//         putchar('|');
//         for (s=node->value.symbol->string; *s; ++s) {
//           if (*s == '|' || *s == '\\') 
//             putchar('\\');
//           putchar(0x80);
//           putchar(*s);
//         }
//         putchar('|');
//       } else {
//         puts(node->value.symbol->string);
//       }
//       break;
//     case nt_function: printf(": <%s>", node->value.function.name); break;
//     case nt_pair: 
//       printf("\n%s car: ", levels[level]);
//       dump_ast(node->value.pair.car, level+1);
//       printf("\n%s cdr: ", levels[level]);
//       dump_ast(node->value.pair.cdr, level+1);
//       break;
// 
//     default:
//       printf("UNRECOGNIZED TYPE\n");
//   }
// }
