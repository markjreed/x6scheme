#include "types.h"

extern error_t _eval_error;
void eval_init(void);
node_t *eval(node_t *expr, node_t *env);
node_t *apply(node_t *fn, node_t *args);
void free_list(node_t *list);
error_t eval_error();
node_t *undefined_symbol();
char stack_low(void);   /* the stacks are nearly full (see eval.c) */
