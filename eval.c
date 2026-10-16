#include "debug.h"
#include "environment.h"
#include "eval.h"
#include "heap.h"
#include "lists.h"
#include "nonstdio.h"
#include "symbol.h"
#include "types.h"
#include <stdint.h>
#ifdef DEBUG
#include <stdio.h>
#endif
#include <stdlib.h>

error_t _eval_error;
node_t *_undefined_symbol;

/* Pre-interned special-form symbols for fast pointer-comparison dispatch. */
static symbol_t *sym_quote;
static symbol_t *sym_define;
static symbol_t *sym_def;
static symbol_t *sym_set;
static symbol_t *sym_lambda;
static symbol_t *sym_amp;
static symbol_t *sym_if;
static symbol_t *sym_begin;

void eval_init(void) {
  sym_quote  = intern("quote");
  sym_define = intern("define");
  sym_def    = intern("def");
  sym_set    = intern("set!");
  sym_lambda = intern("lambda");
  sym_amp    = intern("&");
  sym_if     = intern("if");
  sym_begin  = intern("begin");
}

error_t eval_error() { return _eval_error; }

node_t *undefined_symbol() { return _undefined_symbol; }

/* Call a builtin's C function. The evaluated argument list is not reachable
   from the global env, so protect it as a GC root while the builtin runs
   (builtins allocate result nodes and may trigger an emergency GC). */
static node_t *call_fn(function_t fn, node_t *args) {
  node_t *r;
  gc_push_root(args);
  r = fn(args);
  gc_pop_root();
  return r;
}

/* apply a builtin directly — no TCO needed, it's a C call */
static node_t *apply_builtin(node_t *fn, node_t *args) {
  return call_fn(fn->value.function, args);
}

/*
 * Evaluate each element of an argument list, returning a NEW list of the
 * results.  We must NOT evaluate in place: the argument list is part of a
 * stored expression (e.g. a lambda body) that is reused on every call, so
 * overwriting its cars would corrupt the program (replacing parameter
 * symbols with the values from the first call).
 *
 * Returns the fresh list, or NULL with _eval_error set on failure.
 * A nil argument list yields nil.
 */
static node_t *eval_args(node_t *args, node_t *env) {
  node_t *head, *tail, *val, *cell;

  if (nilp(args))
    return nil;

  head = nil;
  tail = nil;
  /* Protect, across the inner eval() calls (which may allocate heavily and
     trigger an emergency GC): the source arg list + caller's env, and the
     partial result list we're building. We re-point the second root to the
     growing 'head' each iteration via pop/push. */
  gc_push_root(args);
  gc_push_root(env);
  gc_push_root(head);          /* slot that tracks the partial result */
  while (!nilp(args)) {
    gc_pop_root();             /* drop stale head */
    gc_push_root(head);        /* protect current head during eval */
    val = eval(car(args), env);
    if (!val) {
      gc_pop_root(); gc_pop_root(); gc_pop_root();
      return NULL;
    }
    gc_push_root(val);         /* protect val across the cons allocation */
    cell = cons(val, nil);
    gc_pop_root();
    if (nilp(head))
      head = cell;
    else
      cdr(tail) = cell;
    tail = cell;
    args = cdr(args);
  }
  gc_pop_root(); gc_pop_root(); gc_pop_root();
  return head;
}

/*
 * eval — iterative via goto for tail-call optimization.
 *
 * Any recursive call that is in tail position is replaced with:
 *   expr = <new-expr>; env = <new-env>; goto top;
 *
 * This covers:
 *   - both branches of (if ...)
 *   - all but the last expression in a lambda body (non-tail, still recurse)
 *   - the last expression in a lambda body (tail, loop back)
 *   - a direct closure call whose operator is already resolved
 */
static node_t *eval_inner(node_t *expr, node_t *env);

/*
 * Public eval: wraps eval_inner so the active environment is protected as a
 * GC root for the whole call. eval is reentrant (it recurses for non-tail
 * subexpressions), and because of lexical scoping a callee's frame does NOT
 * chain back to its caller's frame — so protecting only the innermost
 * frame (a single slot) would let a caller's frame be swept during a
 * deeply-allocating callee. We therefore PUSH each active env onto the root
 * stack, so the entire chain of in-flight call frames stays rooted.
 *
 * We still keep gc_cur_env pointing at the innermost env (updated here and
 * at eval_inner's tail-call loop) as a convenience, but the push is what
 * actually protects the whole chain.
 */
node_t *eval(node_t *expr, node_t *env) {
  node_t *prev;
  node_t *r;
  gc_push_root(env);
  prev = gc_set_cur_env(env);
  r = eval_inner(expr, env);
  gc_set_cur_env(prev);
  gc_pop_root();
  return r;
}

static node_t *eval_inner(node_t *expr, node_t *env) {
  /* All locals declared at top for C89 compliance (cc65). */
  node_t *op, *args, *result, *sym, *val;
  node_t *fn, *arg_names, *body;
  symbol_t *opsym;

top:
  /* On tail-call loops env may have changed; keep the GC root current. */
  gc_set_cur_env(env);
  _eval_error = et_ok;

#ifdef DEBUG
  printf("Into eval:");
  print_node(expr);
#endif

  /* --- self-evaluating and symbol lookup --- */
  if (expr->type == nt_symbol) {
    result = lookup(env, expr);
#ifdef DEBUG
    debug_printf("looking up '%s'\n", expr->value.symbol->string);
#endif
    if (result)
      return result;
    /* Not in the environment: if it names a builtin, materialize a
       builtin node on demand (so builtins can be passed as values, e.g.
       (apply + '(1 2))). This is the only place a builtin node is ever
       allocated, and only when a builtin is used as a first-class value. */
    if (expr->value.symbol->builtin)
      return make_builtin_node(expr->value.symbol->builtin);
    /* Report via _eval_error/_undefined_symbol; the REPL prints the
       user-facing message. (No printing here — eval is also called during
       prelude load and from builtins, where stray output is noise.) */
    _eval_error = et_undefined;
    _undefined_symbol = expr;
    return NULL;
  }

  if (expr->type != nt_pair) {
    return expr;  /* integer, builtin, closure — self-evaluating */
  }

  if (!listp(expr)) {
    _eval_error = et_syntax;
    return NULL;
  }

  op   = car(expr);
  args = cdr(expr);

  /* --- already-resolved operator (e.g. ((lambda ...) args)) --- */
  if (op->type == nt_builtin) {
    args = eval_args(args, env);
    if (!args && _eval_error) return NULL;
    return apply_builtin(op, args);
  }

  if (op->type == nt_closure) {
    args = eval_args(args, env);
    if (!args && _eval_error) return NULL;
    fn = op;
    goto apply_closure;
  }

  /* --- special forms and symbol-headed expressions --- */
  if (op->type != nt_symbol) {
    _eval_error = et_syntax;
    return NULL;
  }

  opsym = op->value.symbol;

  if (opsym == sym_quote) {
    if (nilp(args) || !nilp(cdr(args))) {
#ifdef DEBUG
      printf("arity error %s:%d", __FILE__, __LINE__);
#endif
      _eval_error = et_arity;
      return NULL;
    }
    return car(args);

  } else if (opsym == sym_define || opsym == sym_def) {
    if (nilp(args) || nilp(cdr(args)) || !nilp(cdr(cdr(args)))) {
#ifdef DEBUG
      printf("arity error %s:%d", __FILE__, __LINE__);
#endif
      _eval_error = et_arity;
      return NULL;
    }
    sym = car(args);
    if (sym->type != nt_symbol) {
      _eval_error = et_type;
      return NULL;
    }
    val = eval(cadr(args), env);
    if (!val) return NULL;
    _eval_error = make_binding(env, sym, val);
    if (_eval_error) return NULL;
    return sym;

  } else if (opsym == sym_set) {
    if (nilp(args) || nilp(cdr(args)) || !nilp(cdr(cdr(args)))) {
#ifdef DEBUG
      printf("arity error %s:%d", __FILE__, __LINE__);
#endif
      _eval_error = et_arity;
      return NULL;
    }
    sym = car(args);
    result = lookup(env, sym);
    if (!result) {
      _eval_error = et_undefined;
      _undefined_symbol = sym;
      return NULL;
    }
    val = eval(cadr(args), env);
    if (!val) return NULL;
    _eval_error = set_binding(env, sym, val);
    if (_eval_error) {
      _undefined_symbol = sym;
      return NULL;
    }
    return result;

  } else if (opsym == sym_lambda || opsym == sym_amp) {
    if (nilp(args) || nilp(cdr(args))) {
#ifdef DEBUG
      printf("arity error %s:%d", __FILE__, __LINE__);
#endif
      _eval_error = et_arity;
      return NULL;
    }
    return make_closure_node(env, car(args), cdr(args));

  } else if (opsym == sym_if) {
    /* Check for exactly 3 args without calling length(). */
    if (nilp(args) || nilp(cdr(args)) || nilp(cddr(args)) || !nilp(cdr(cddr(args)))) {
#ifdef DEBUG
      printf("arity error %s:%d", __FILE__, __LINE__);
#endif
      _eval_error = et_arity;
      return NULL;
    }
    /* Tail call: evaluate condition, then loop on the chosen branch. */
    result = eval(car(args), env);
    if (!result && _eval_error) return NULL;
    if (!nilp(result)) {
      expr = cadr(args);
    } else {
      expr = caddr(args);
    }
    goto top;

  } else if (opsym == sym_begin) {
    /* (begin e1 e2 ... eN): evaluate each in order, return the last.
       (begin) with no forms yields nil. All but the last are non-tail;
       the last is a tail call (loop back to top) so begin is TCO-safe. */
    if (nilp(args))
      return nil;
    while (!nilp(cdr(args))) {
      result = eval(car(args), env);
      if (!result) return NULL;
      args = cdr(args);
    }
    expr = car(args);   /* last form: tail position */
    goto top;

  } else {
    /* Named function call. Resolve the operator in this order:
         1. a binding in the environment (lets users shadow/define)
         2. the symbol's builtin function pointer (zero-heap builtins)
       then evaluate args into a fresh list and apply. */
    result = lookup(env, op);
    if (result) {
      op = result;
    } else if (opsym->builtin) {
      /* Builtin not shadowed by an env binding: call it directly,
         no builtin node ever allocated. */
      args = eval_args(args, env);
      if (!args && _eval_error) return NULL;
      return call_fn(opsym->builtin, args);
    } else {
      _eval_error = et_undefined;
      _undefined_symbol = op;
      return NULL;
    }

    if (op->type == nt_builtin) {
      args = eval_args(args, env);
      if (!args && _eval_error) return NULL;
      return apply_builtin(op, args);
    }

    if (op->type != nt_closure) {
      _eval_error = et_type;
      return NULL;
    }

    args = eval_args(args, env);
    if (!args && _eval_error) return NULL;
    fn = op;
    goto apply_closure;
  }

  /*
   * apply_closure: bind formals to already-evaluated args, then
   * iterate through the body, looping back to top for the last form.
   * This is where lambda tail calls get their TCO.
   */
apply_closure:
  /* fn = closure node: (captured-env . (formals . body...)).
     Protect the evaluated args and the new frame across make_binding
     allocations (an emergency GC here must not reclaim them). */
  gc_push_root(args);
  env = make_env(car(fn));
  gc_push_root(env);
  for (arg_names = cadr(fn); !nilp(arg_names); arg_names = cdr(arg_names)) {
    if (nilp(args)) {
#ifdef DEBUG
      printf("arity error %s:%d", __FILE__, __LINE__);
#endif
      _eval_error = et_arity;
      gc_pop_root(); gc_pop_root();
      return NULL;
    }
    make_binding(env, car(arg_names), car(args));
    args = cdr(args);
  }
  if (!nilp(args)) {
#ifdef DEBUG
    printf("arity error %s:%d", __FILE__, __LINE__);
#endif
    _eval_error = et_arity;
    gc_pop_root(); gc_pop_root();
    return NULL;
  }
  gc_pop_root(); gc_pop_root();
  /* The active frame is now this new env. Register it as the current-env
     GC root BEFORE evaluating the body: the non-tail forms below recurse
     into eval (which can trigger an emergency GC), and this frame — holding
     the parameter bindings — is reachable only through gc_cur_env. Without
     this, a GC during a non-final body form would sweep the frame and free
     the parameters out from under the still-running body. */
  gc_set_cur_env(env);
  /* Evaluate all but the last body form normally (non-tail). */
  body = cddr(fn);
  while (!nilp(cdr(body))) {
    result = eval(car(body), env);
    if (!result) return NULL;
    gc_set_cur_env(env);   /* restore after the recursive eval changed it */
    body = cdr(body);
  }
  /* Last body form: tail call — loop back to top (which re-sets cur_env). */
  expr = car(body);
  goto top;
}

/*
 * apply — kept for external callers (builtins.c uses it).
 * Internally eval uses apply_closure directly via goto.
 */
node_t *apply(node_t *fn, node_t *args) {
  node_t *env, *arg_names, *body, *result;

  if (fn->type != nt_builtin && fn->type != nt_closure) {
    _eval_error = et_type;
    return NULL;
  }
  if (fn->type == nt_builtin)
    return (fn->value.function)(args);

  /* For the external apply (e.g. builtin_apply), we still recurse into
     eval for the body — TCO inside eval handles any tail calls within. */
  env = make_env(car(fn));
  for (arg_names = cadr(fn); !nilp(arg_names); arg_names = cdr(arg_names)) {
    if (nilp(args)) {
      _eval_error = et_arity;
      return NULL;
    }
    make_binding(env, car(arg_names), car(args));
    args = cdr(args);
  }
  if (!nilp(args)) {
    _eval_error = et_arity;
    return NULL;
  }
  result = nil;
  for (body = cddr(fn); !nilp(body); body = cdr(body)) {
    result = eval(car(body), env);
    if (!result) return result;
  }
  return result;
}
