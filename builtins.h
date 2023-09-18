#ifndef __BUILTINS_H__
#define __BUILTINS_H__ 1
#include "types.h"

node_t *builtin_add(node_t *args);
node_t *builtin_sub(node_t *args);
node_t *builtin_mul(node_t *args);
node_t *builtin_div(node_t *args);
node_t *builtin_car(node_t *args);
node_t *builtin_cdr(node_t *args);
node_t *builtin_cons(node_t *args);
node_t *builtin_free(node_t *args);
node_t *builtin_peek(node_t *args);
node_t *builtin_poke(node_t *args);
node_t *builtin_sys(node_t *args);
node_t *builtin_vpeek(node_t *args);
node_t *builtin_vpoke(node_t *args);

#endif
