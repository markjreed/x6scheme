#ifndef __ENVIRONMENT_H__
#define __ENVIRONMENT_H__ 1
#include "lists.h"

node_t *make_env(node_t *parent);
node_t *find_binding(node_t *env, node_t *symbol);
node_t *lookup(node_t *env, node_t *symbol);
/* define: bind in the current frame only (shadows parent bindings) */
error_t make_binding(node_t *env, node_t *symbol, node_t *value);
/* set!: walk the parent chain and mutate an existing binding */
error_t set_binding(node_t *env, node_t *symbol, node_t *value);
void remove_binding(node_t *env, node_t *symbol);
#endif
