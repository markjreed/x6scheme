#include "environment.h"

node_t *make_env(node_t *parent) { return cons(parent, nil); }

node_t *find_binding(node_t *env, node_t *symbol) {
  node_t *parent = car(env);
  node_t *bindings = cdr(env);

  while (!nilp(bindings)) {
    node_t *binding = car(bindings);
    node_t *sym = car(binding);
    if (sym->value.symbol == symbol->value.symbol) {
      return binding;
    }
    bindings = cdr(bindings);
  }

  if (nilp(parent)) {
    return nil;
  }

  return find_binding(parent, symbol);
}

node_t *lookup(node_t *env, node_t *symbol) {
  node_t *binding = find_binding(env, symbol);
  if (!nilp(binding)) {
    return cdr(binding);
  } else {
    return (node_t *)0;
  }
}

error_t make_binding(node_t *env, node_t *symbol, node_t *value) {
  node_t *binding = find_binding(env, symbol);
  if (!nilp(binding)) {
    cdr(binding) = value;
  } else {
    binding = cons(symbol, value);
    cdr(env) = cons(binding, cdr(env));
  }
  return et_ok;
}

void remove_binding(node_t *env, node_t *symbol) {
  node_t *binding;
  node_t *bindings = cdr(env);
  node_t *prev = env;

  while (!nilp(bindings)) {
    node_t *binding = car(bindings);
    node_t *sym = car(binding);
    if (sym->value.symbol == symbol->value.symbol) {
      cdr(prev) = cdr(binding);
      return;
    }
    prev = bindings;
    bindings = cdr(bindings);
  }
}
