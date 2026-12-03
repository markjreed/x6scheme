#include "eval.h"
#include "heap.h"
#include "lists.h"
#include "symbol.h"
#include "types.h"
#include <stdlib.h>

char *node_types[] = {"nil", "integer", "symbol", "pair", "function"};

node_t *make_integer_node(const integer_t value) {
  node_t *node = make_node(nt_integer);
  node->value.integer = value;
  return node;
}

/* Allocates nothing on the node heap: returns the symbol's own node. */
node_t *make_symbol_node(const char *value) {
  return symbol_node(intern(value));
}

node_t *make_builtin_node(function_t func) {
  node_t *node = make_node(nt_builtin);
  node->value.function = func;
  return node;
}

node_t *make_closure_node(node_t *env, node_t *args, node_t *body) {
  node_t *rest, *node;
  rest = cons(args, body);
  gc_push_root(rest);        /* keep rest alive across the second allocation */
  node = cons(env, rest);
  gc_pop_root();
  node->type = nt_closure;
  return node;
}
