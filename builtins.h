#ifndef __BUILTINS_H__
#define __BUILTINS_H__ 1
#include "types.h"

node_t *builtin_car(node_t *args);
node_t *builtin_cdr(node_t *args);
node_t *builtin_cons(node_t *args);

#endif
