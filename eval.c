#include "environment.h"
#include "eval.h"
#include "lists.h"
#include "symbol.h"
#include "types.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

error_t _eval_error;

error_t eval_error() {
    return _eval_error;
}

void free_list(node_t *list) {
  if (nilp(list)) 
    return;
  if (list->type == nt_pair)
    free_list(cdr(list));
  free(list);
}

node_t *copy_list(node_t *list) {
  node_t *a, *p;

  if (nilp(list))
    return nil;

  if (!listp(list)) {
    a = make_node(list->type);
    memcpy(a, list, sizeof(node_t));
    return a;
  }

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
  node_t *env, *arg_names, *body, *closure, *result;
  function_t *func;

  if (fn->type != nt_function) {
    _eval_error = et_type;
    printf("node type is not function in apply()");
    return NULL;
  }
  func = &(fn->value.function);

  if (func->is_native)
    return (*func->body.native)(args);

  closure = func->body.closure;
  env = make_env(car(closure));
  for (arg_names = car(cdr(closure)); !nilp(arg_names); arg_names = cdr(arg_names)) {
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
  for (body = cdr(cdr(closure)); !nilp(body); body = cdr(body)) {
    result = eval(car(body), env);
    if (!result) {
      return result;
    }
   }
   return result;
}

node_t *eval(node_t *expr, node_t *env) {
  node_t *op, *args;

  if (expr->type == nt_symbol) {
    node_t *result = lookup(env, expr);
    if (nilp(result)) {
      _eval_error = et_undefined;
      return NULL; 
    }
    return lookup(env, expr);
  } else if (expr->type != nt_pair) {
    return expr;
  }

  if (!listp(expr)) {
    _eval_error = et_syntax;
    return NULL;
  }

  op = car(expr);
  args = cdr(expr);

  if (op->type == nt_symbol) {
    if (0 == strcasecmp(op->value.symbol->string, "quit")) {
      __asm__("stz $01");
      __asm__("jmp ($fffc)");
      exit(0);
    }
    if (0 == strcasecmp(op->value.symbol->string, "quote")) {
      if (nilp(args) || !nilp(cdr(args))) {
        _eval_error = et_arity;
        return NULL;
      }
      _eval_error = et_ok;
      return car(args);
    } else if (0 == strcasecmp(op->value.symbol->string, "define")) {
      node_t *sym, *val;
      if (nilp(args) || nilp(cdr(args)) || !nilp(cdr(cdr(args)))) {
        _eval_error = et_arity;
        return NULL;
      }
      sym = car(args);
      if (sym->type != nt_symbol) {
        _eval_error = et_type;
        return NULL;
      }
      val = eval(car(cdr(args)), env);
      if (!val) {
        return NULL;
      }
      if (val->type == nt_function && val->value.function.name == intern("lambda")) {
        val->value.function.name = sym->value.symbol;
      }
      _eval_error = make_binding(env, copy_list(sym), copy_list(val));
      if (_eval_error) 
        return NULL;
      return sym;
    } else if (0 == strcasecmp(op->value.symbol->string, "lambda")) {
       if (nilp(args) || nilp(cdr(args))) {
         _eval_error = et_arity;
         return NULL;
       }
       return make_closure_node("lambda", env, car(args), cdr(args));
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

      return apply(op, args);
   }
 }
 _eval_error = et_syntax;
 return NULL;
}
