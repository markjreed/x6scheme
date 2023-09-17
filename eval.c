#include "environment.h"
#include "types.h"
#include <stdio.h>
#include <string.h>

static error_t _error;

error_t eval_error() {
    return _error;
}

node_t *eval(node_t *expr, node_t *env) {
  node_t *op, *args;

  if (expr->type == nt_symbol) {
    node_t *result = lookup(env, expr);
    if (nilp(result)) {
      _error = et_undefined;
      return NULL; 
    }
    return lookup(env, expr);
  } else if (expr->type != nt_pair) {
    return expr;
  }

  if (!listp(expr)) {
    _error = et_syntax;
    return NULL;
  }

  op = car(expr);
  args = cdr(expr);

  if (op->type == nt_symbol) {
    if (0 == strcasecmp(op->value.symbol->string, "quote")) {
      if (nilp(args) || !nilp(cdr(args))) {
        _error = et_arity;
        return NULL;
      }
      _error = et_ok;
      return car(args);
    } else if (0 == strcasecmp(op->value.symbol->string, "define")) {
      node_t *sym, *val;
      if (nilp(args) || nilp(cdr(args)) || !nilp(cdr(cdr(args)))) {
        _error = et_arity;
        return NULL;
      }
      sym = car(args);
      if (sym->type != nt_symbol) {
        _error = et_type;
        return NULL;
      }
      val = eval(car(cdr(args)), env);
      if (!val) {
        return NULL;
      }
      _error = make_binding(env, sym, val);
      if (_error) 
        return NULL;
      return sym;
    }
 }
 _error = et_syntax;
 return NULL;
}
