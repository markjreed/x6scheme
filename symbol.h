#ifndef __SYMBOL_H__
#define __SYMBOL_H__ 1
#include "types.h"

symbol_t *intern(const char *string);
int total_symbol_size(void);
#endif
