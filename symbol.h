#ifndef __SYMBOL_H__
#define __SYMBOL_H__ 1
#include "types.h"

symbol_t *intern(const char *string);
symbol_t *intern_builtin(const char *string, function_t fn);
symbol_t *gensym(void);
unsigned int mem_avail(void);          /* main RAM left for symbols */
#if defined(__CX16__)
void mem_reclaim(char *from, char *upto);  /* prelude text now unused */
char *mem_take_top(unsigned size);         /* a temporary buffer, or NULL */
void mem_give_top(unsigned size);          /* release it, most recent first */
#endif
#endif
