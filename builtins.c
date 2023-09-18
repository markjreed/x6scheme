#include "eval.h"
#include "lists.h"
#include "types.h"
#include <stdio.h>

node_t *builtin_car(node_t *args) {
  if (nilp(args) || !nilp(cdr(args))) {
    _eval_error = et_arity;
    return NULL;
  }

  if (nilp(car(args))) {
    return nil;
  } else if (car(args)->type != nt_pair)  {
    _eval_error = et_type;
    return NULL;
  } else {
    _eval_error = et_ok;
    return car(car(args));
  }
}

node_t *builtin_cdr(node_t *args) {
  if (nilp(args) || !nilp(cdr(args))) {
    _eval_error = et_arity;
    return NULL;
  }

  if (nilp(car(args))) {
    return nil;
  } else if (car(args)->type != nt_pair)  {
    _eval_error = et_type;
    return NULL;
  } else {
    _eval_error = et_ok;
    return cdr(car(args));
  }
}

node_t *builtin_cons(node_t *args) {
  if (nilp(args) || nilp(cdr(args)) || !nilp(cdr(cdr(args)))) {
    _eval_error = et_arity;
    return NULL;
  }
  _eval_error = et_ok;
  return cons(car(args), car(cdr(args)));
}
