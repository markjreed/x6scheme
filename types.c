#include <stdio.h>
#include <stdlib.h>
#include "eval.h"
#include "lists.h"
#include "symbol.h"
#include "types.h"

node_t *make_node(node_type_t type) {
  node_t *node = (node_t *)malloc(sizeof(node_t));
  node->type = type;
  return node;
}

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

function_t *make_function(const char *name, char is_native) {
  function_t *function = (function_t *)malloc(sizeof(function_t));
  function->name = intern(name);
  function->is_native = is_native;
  return function;
}

node_t *make_native_node(const char *name, node_t *(*func)(node_t *)) {
  node_t *node = make_node(nt_function);
  function_t *function = make_function(name, 1);
  function->body.native = func;
  node->value.function = function;
  return node;
}

node_t *make_closure_node(char *name, node_t *env, node_t *args, node_t
*body) {
  node_t *node = make_node(nt_function);
  function_t *function = make_function(name, 0);
  function->body.closure = cons(env, cons(args, body));
  node->value.function = function;
  return node;
}
