#include "types.h"

extern error_t _eval_error;
node_t *eval(node_t *expr, node_t *env);
void free_list(node_t *list);
error_t eval_error();
symbol_t *undefined_symbol();

