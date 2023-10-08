#ifndef __DEBUG_H__ 
#define __DEBUG_H__ 1
#include "types.h"
void dump_ast(node_t *node, char level);
void debug_putc(char ch);
void debug_puts(char *s);
void debug_printf(char *fmt, ...);
#endif
