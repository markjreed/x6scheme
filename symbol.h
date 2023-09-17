#ifndef __SYMBOL_H__
#define __SYMBOL_H__ 1
#include "types.h"

extern symbol_t *globals;
symbol_t *intern(const char *string);
#endif
