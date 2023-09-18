#include "environment.h"
#include "types.h"
#include <stdio.h>
#include <string.h>

error_t _eval_error;

error_t eval_error() {
    return _eval_error;
}

node_t *copy_list(node_t *list) {
  node_t *a, *p;
  if (nilp(list))
    return nil;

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
  if (fn->type != nt_function ||
      !fn->value.function->is_native) {
    _eval_error = et_type;
    return NULL;
  }
  return (*(fn->value.function->body.native))(args);
}

node_t *eval(node_t *expr, node_t *env) {
  node_t *op, *args;

  printf("Into eval, expr->type == %d\n",expr->type);

  if (expr->type == nt_symbol) {
    node_t *result = lookup(env, expr);
    printf("evaluating a symbol: %s (%x)\n", expr->value.symbol->string, expr->value.symbol);
    if (nilp(result)) {
      _eval_error = et_undefined;
      printf("Undefined symbol: "); print_node(expr);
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
      _eval_error = make_binding(env, sym, val);
      if (_eval_error) 
        return NULL;
      return sym;
    } else {
      node_t *p;
      printf("Evaluating a function: %s\n", op->value.symbol->string);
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
