#ifndef __SYMBOL_H__
#define __SYMBOL_H__ 1
#include "types.h"

symbol_t *intern(const char *string);
symbol_t *intern_builtin(const char *string, function_t fn);
int total_symbol_size(void);
symbol_t *gensym(void);
unsigned int sym_arena_avail(void);  /* bytes left in the golden-RAM arena */
#endif
