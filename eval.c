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

void eval_init(void) {
  sym_quote  = intern("quote");
  sym_define = intern("define");
  sym_def    = intern("def");
  sym_set    = intern("set!");
  sym_lambda = intern("lambda");
  sym_amp    = intern("&");
  sym_if     = intern("if");
}

error_t eval_error() { return _eval_error; }

node_t *undefined_symbol() { return _undefined_symbol; }

/* apply a builtin directly — no TCO needed, it's a C call */
static node_t *apply_builtin(node_t *fn, node_t *args) {
  return (fn->value.function)(args);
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
  while (!nilp(args)) {
    val = eval(car(args), env);
    if (!val)
      return NULL;
    cell = cons(val, nil);
    if (nilp(head))
      head = cell;
    else
      cdr(tail) = cell;
    tail = cell;
    args = cdr(args);
  }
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
node_t *eval(node_t *expr, node_t *env) {
  /* All locals declared at top for C89 compliance (cc65). */
  node_t *op, *args, *result, *sym, *val;
  node_t *fn, *arg_names, *body;
  symbol_t *opsym;

top:
  _eval_error = et_ok;

#ifdef DEBUG
  printf("Into eval:");
  print_node(expr);
#endif

  /* --- self-evaluating and symbol lookup --- */
  if (expr->type == nt_symbol) {
    result = lookup(env, expr);
    debug_printf("looking up '%s'\n", expr->value.symbol->string);
    if (result)
      return result;
    /* Not in the environment: if it names a builtin, materialize a
       builtin node on demand (so builtins can be passed as values, e.g.
       (apply + '(1 2))). This is the only place a builtin node is ever
       allocated, and only when a builtin is used as a first-class value. */
    if (expr->value.symbol->builtin)
      return make_builtin_node(expr->value.symbol->builtin);
    _eval_error = et_undefined;
    putstr("undefined symbol is:"); print_node(expr);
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
      putstr("undefined symbol is:"); print_node(sym);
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
      return opsym->builtin(args);
    } else {
      _eval_error = et_undefined;
      putstr("undefined symbol is:"); print_node(op);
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
  /* fn = closure node: (captured-env . (formals . body...)) */
  env = make_env(car(fn));
  for (arg_names = cadr(fn); !nilp(arg_names); arg_names = cdr(arg_names)) {
    if (nilp(args)) {
#ifdef DEBUG
      printf("arity error %s:%d", __FILE__, __LINE__);
#endif
      _eval_error = et_arity;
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
    return NULL;
  }
  /* Evaluate all but the last body form normally (non-tail). */
  body = cddr(fn);
  while (!nilp(cdr(body))) {
    result = eval(car(body), env);
    if (!result) return NULL;
    body = cdr(body);
  }
  /* Last body form: tail call — loop back to top. */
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
