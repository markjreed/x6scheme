#include "debug.h"
#include "builtins.h"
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
#include <string.h>

error_t _eval_error;
node_t *_undefined_symbol;

error_t eval_error() { return _eval_error; }

node_t *undefined_symbol() { return _undefined_symbol; }

// make a shallow copy of a node/list
node_t *copy_list(node_t *list) {
  node_t *a, *p;

  if (nilp(list))
    return nil;

  if (!listp(list))
    return list;

  a = cons(car(list), nil);
  p = a;
  list = cdr(list);
  while (!nilp(list)) {
    cdr(p) = cons(car(list), nil);
    p = cdr(p);
    list = cdr(list);
  }
  return a;
}

node_t *apply(node_t *fn, node_t *args) {
  node_t *env, *arg_names, *body, *result;

  if (fn->type != nt_builtin && fn->type != nt_closure) {
    _eval_error = et_type;
    return NULL;
  }
  if (fn->type == nt_builtin)
    return (fn->value.function)(args);

  env = make_env(car(fn));
  for (arg_names = cadr(fn); !nilp(arg_names);
       arg_names = cdr(arg_names)) {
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
  for (body = cddr(fn); !nilp(body); body = cdr(body)) {
    result = eval(car(body), env);
    if (!result) {
      return result;
    }
  }
  return result;
}

node_t *eval(node_t *expr, node_t *env) {
  node_t *op, *args;
  long t1;
  _eval_error = et_ok;
#ifdef DEBUG
  putstr("Into eval(");
  putlong(expr);
  putstr("):");
  print_node(expr);
#endif 

  if (expr->type == nt_symbol) {
    node_t *result = lookup(env, expr);
#ifdef DEBUG
    debug_printf("looking up '%s'\n", expr->value.symbol->string);
#endif
    //printf("evaling a symbol\n");
    if (!result) {
      _eval_error = et_undefined;
        putstr("undefined symbol is:");print_node(expr);
      _undefined_symbol = expr;
      return NULL;
    }
    return result;
  } else if (expr->type != nt_pair) {
    //printf("not a pair\n");
    return expr;
  }

  if (!listp(expr)) {
    _eval_error = et_syntax;
    return NULL;
  }

  op = car(expr);
  //printf("op is "); print_node(op);
  args = cdr(expr);

  if (op->type == nt_closure || op->type == nt_builtin) {
#ifdef DEBUG
    putstr("Got a function!");
#endif
    return apply(op, args);
  } else if (op->type == nt_symbol) {
    //printf("op is a symbol\n");
    if (0 == strcasecmp(op->value.symbol->string, "quote")) {
      if (nilp(args) || !nilp(cdr(args))) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
        _eval_error = et_arity;
        return NULL;
      }
      _eval_error = et_ok;
      return car(args);
    } else if (0 == strcasecmp(op->value.symbol->string, "define")
            || 0 == strcasecmp(op->value.symbol->string, "d")
            || 0 == strcasecmp(op->value.symbol->string, "def")) {
      node_t *sym, *val;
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
      if (!val) {
        return NULL;
      }
      _eval_error = make_binding(env, sym, val);
      if (_eval_error)
        return NULL;
      return sym;
    } else if (0 == strcasecmp(op->value.symbol->string, "set!")) {
      node_t *sym, *old, *new;
      if (nilp(args) || nilp(cdr(args)) || !nilp(cdr(cdr(args)))) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
        _eval_error = et_arity;
        return NULL;
      }
      sym = car(args);
      old = lookup(env, sym);
      if (!old) {
        _eval_error = et_undefined;
        putstr("undefined symbol is:");print_node(sym);
        _undefined_symbol = sym;
        return NULL;
      }
      new = eval(cadr(args), env);
      if (!new) {
        return NULL;
      }
      _eval_error = make_binding(env, sym, new);
      if (_eval_error)
        return NULL;
      return old;
    } else if (0 == strcasecmp(op->value.symbol->string, "lambda")
             ||0 == strcmp(op->value.symbol->string, "&")) {
      if (nilp(args) || nilp(cdr(args))) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
        _eval_error = et_arity;
        return NULL;
      }
      return make_closure_node(env, car(args), cdr(args));
    } else if (0 == strcasecmp(op->value.symbol->string, "if")) {
      if (length(args) != 3) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
        _eval_error = et_arity;
        return NULL;
      }
      if (!nilp(eval(car(args), env))) {
        return eval(cadr(args), env);
      } else {
        return eval(caddr(args), env);
      }
    } else {
      node_t *p;
      if (!(op = eval(op, env))) {
        return NULL;
      }
      args = copy_list(args);
      p = args;
      while (!nilp(p)) {
        if (!(car(p) = eval(car(p), env)))
          return NULL;
        p = cdr(p);
      }

#ifdef DEBUG
      printf("about to call apply:"); print_node(cons(op, args));
#endif 
      return apply(op, args);
    }
  }
  _eval_error = et_syntax;
  return NULL;
}
