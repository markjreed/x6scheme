/* No recursion in this file: static locals avoid cc65's slow software-stack
   addressing. (Do not add recursive functions here.) */
#pragma static-locals(on)
#include "environment.h"
#include "heap.h"

node_t *make_env(node_t *parent) { return cons(parent, nil); }

/* Search only the current frame's alist (does not walk parents). */
static node_t *find_local_binding(node_t *env, node_t *symbol) {
  node_t *bindings = cdr(env);
  node_t *binding;
  while (!nilp(bindings)) {
    binding = car(bindings);
    if (car(binding) == symbol)   /* one node per symbol */
      return binding;
    bindings = cdr(bindings);
  }
  return nil;
}

/* Search the full environment chain (current frame + all parents). */
node_t *find_binding(node_t *env, node_t *symbol) {
  node_t *bindings, *binding;
  /* Never bound anywhere => cannot be found; skip the walk entirely. */
  if (!sym_bound(sym_of(symbol)))
    return nil;
  /* Iterative (not recursive) walk: recursion is expensive under cc65's
     software stack. */
  while (!nilp(env)) {
    for (bindings = cdr(env); !nilp(bindings); bindings = cdr(bindings)) {
      binding = car(bindings);
      if (car(binding) == symbol)   /* one node per symbol */
        return binding;
    }
    env = car(env);  /* parent */
  }
  return nil;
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
  sym_bound(sym_of(symbol)) = 1;
  if (!nilp(binding)) {
    cdr(binding) = value;
    gc_wb(binding);
  } else {
    /* Neither the (possibly brand-new) value nor the binding is reachable
       until linked into env; root them across the two allocations. */
    gc_push_root(value);
    gc_push_root(symbol);
    binding = cons(symbol, value);
    gc_push_root(binding);
    cdr(env) = cons(binding, cdr(env));
    gc_wb(env);
    gc_pop_root(); gc_pop_root(); gc_pop_root();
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
  gc_wb(binding);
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
    if (sym == symbol) {
      cdr(prev) = cdr(bindings);
      gc_wb(prev);
      return;
    }
    prev = bindings;
    bindings = cdr(bindings);
  }
}
