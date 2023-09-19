#include <stdio.h>
#include <stdlib.h>
#include "eval.h"
#include "heap.h"
#include "lists.h"
#include "symbol.h"
#include "types.h"

char *node_types[] = { "nil", "integer", "symbol", "pair", "function" };

node_t *make_integer_node(const long value) {
  node_t *node = make_node(nt_integer);
  node->value.integer = value;
  return node;
}

node_t *make_symbol_node(const char *value) {
  node_t *node = make_node(nt_symbol);
  node->value.symbol = intern(value);
  return node;
}

node_t *make_native_node(const char *name, node_t *(*func)(node_t *)) {
  node_t *node = make_node(nt_function);
  node->value.function.name = intern(name);
  node->value.function.is_native = 1;
  node->value.function.body.native = func;
  return node;
}

node_t *make_closure_node(char *name, node_t *env, node_t *args, node_t *body)
{
  node_t *node = make_node(nt_function);
  node->value.function.name = intern(name);
  node->value.function.is_native = 0;
  node->value.function.body.closure = cons(env, cons(args, body));
  return node;
}
