#include "environment.h"

node_t *make_env(node_t *parent) { return cons(parent, nil); }

/* Search only the current frame's alist (does not walk parents). */
static node_t *find_local_binding(node_t *env, node_t *symbol) {
  node_t *bindings = cdr(env);
  node_t *binding;
  while (!nilp(bindings)) {
    binding = car(bindings);
    if (car(binding)->value.symbol == symbol->value.symbol)
      return binding;
    bindings = cdr(bindings);
  }
  return nil;
}

/* Search the full environment chain (current frame + all parents). */
node_t *find_binding(node_t *env, node_t *symbol) {
  node_t *binding = find_local_binding(env, symbol);
  if (!nilp(binding))
    return binding;
  env = car(env);  /* walk to parent */
  if (nilp(env))
    return nil;
  return find_binding(env, symbol);
}

node_t *lookup(node_t *env, node_t *symbol) {
  node_t *binding = find_binding(env, symbol);
  if (!nilp(binding))
    return cdr(binding);
  return (node_t *)0;
}

/* define: always creates or updates a binding in the current frame only.
   Does NOT walk the parent chain - gives proper shadowing semantics. */
error_t make_binding(node_t *env, node_t *symbol, node_t *value) {
  node_t *binding = find_local_binding(env, symbol);
  if (!nilp(binding)) {
    cdr(binding) = value;
  } else {
    binding = cons(symbol, value);
    cdr(env) = cons(binding, cdr(env));
  }
  return et_ok;
}

/* set!: walks the parent chain and mutates an existing binding.
   Returns et_undefined if the symbol is not found anywhere. */
error_t set_binding(node_t *env, node_t *symbol, node_t *value) {
  node_t *binding = find_binding(env, symbol);
  if (nilp(binding))
    return et_undefined;
  cdr(binding) = value;
  return et_ok;
}

void remove_binding(node_t *env, node_t *symbol) {
  node_t *bindings = cdr(env);
  node_t *prev = env;
  node_t *binding;
  node_t *sym;
  while (!nilp(bindings)) {
    binding = car(bindings);
    sym = car(binding);
    if (sym->value.symbol == symbol->value.symbol) {
      cdr(prev) = cdr(bindings);
      return;
    }
    prev = bindings;
    bindings = cdr(bindings);
  }
}
