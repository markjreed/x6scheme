#include "eval.h"
#include "heap.h"
#include "lists.h"
#include "symbol.h"
#include "types.h"
#include <stdlib.h>

char *node_types[] = {"nil", "integer", "symbol", "pair", "function"};

/* One shared node for each small integer, -1..15: literals and results
   in this range take no heap block. Sharing is safe because a node is
   never changed after it is made; these live outside the heap, so the GC
   never marks or frees them. */
#define SMALL_INT_MIN (-1)
#define SMALL_INT_MAX 15
static node_t small_ints[SMALL_INT_MAX - SMALL_INT_MIN + 1] = {
  {nt_integer, {-1}}, {nt_integer, {0}}, {nt_integer, {1}}, {nt_integer, {2}}, {nt_integer, {3}}, {nt_integer, {4}},
  {nt_integer, {5}}, {nt_integer, {6}}, {nt_integer, {7}}, {nt_integer, {8}}, {nt_integer, {9}}, {nt_integer, {10}},
  {nt_integer, {11}}, {nt_integer, {12}}, {nt_integer, {13}}, {nt_integer, {14}}, {nt_integer, {15}}
};
node_t *make_integer_node(const integer_t value) {
  node_t *node;
  if (value >= SMALL_INT_MIN && value <= SMALL_INT_MAX)
    return &small_ints[value - SMALL_INT_MIN];
  node = make_node(nt_integer);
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
