#ifndef __NUMBERS_H__
#define __NUMBERS_H__ 1
#include "types.h"
/* numbers.c: the arithmetic and comparison builtins */
node_t *builtin_add(node_t *args);
node_t *builtin_sub(node_t *args);
node_t *builtin_mul(node_t *args);
node_t *builtin_div(node_t *args);
node_t *builtin_abs(node_t *args);
node_t *builtin_quotient(node_t *args);
node_t *builtin_remainder(node_t *args);
node_t *builtin_modulo(node_t *args);
node_t *builtin_lt(node_t *args);
node_t *builtin_le(node_t *args);
node_t *builtin_eq(node_t *args);
node_t *builtin_ge(node_t *args);
node_t *builtin_gt(node_t *args);
node_t *builtin_eqp(node_t *args);
node_t *builtin_numberp(node_t *args);
node_t *builtin_integerp(node_t *args);
node_t *builtin_exactp(node_t *args);
node_t *builtin_inexactp(node_t *args);
node_t *builtin_exact(node_t *args);
node_t *builtin_floor(node_t *args);
node_t *builtin_fp_func(node_t *args);
#endif
