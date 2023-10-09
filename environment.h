#ifndef __ENVIRONMENT_H__
#define __ENVIRONMENT_H__ 1
#include "lists.h"

node_t *make_env(node_t *parent);
node_t *lookup(node_t *env, node_t *symbol);
error_t make_binding(node_t *env, node_t *symbol, node_t *value);
void remove_binding(node_t *env, node_t *symbol);
#endif
