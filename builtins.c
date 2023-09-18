#include "eval.h"
#include "lists.h"
#include "types.h"
#include <stdio.h>
#include <stdlib.h>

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

node_t *builtin_add(node_t *args) {
  node_t *result = make_integer_node(0);
  node_t *p;
  for (p=args; !nilp(p); p=cdr(p)) {
    // printf("p=%x, p->type=%d, cdr(p)=%x:", p, p->type, cdr(p)); print_node(p);
    if (car(p)->type != nt_integer) {
      _eval_error = et_type;
      free(result);
      return NULL;
    }
    result->value.integer += car(p)->value.integer;
  }
  return result;
}

node_t *builtin_mul(node_t *args) {
  node_t *result = make_integer_node(1);
  node_t *p;
  for (p=args; !nilp(p); p=cdr(p)) {
    // printf("p=%x, p->type=%d, cdr(p)=%x:", p, p->type, cdr(p)); print_node(p);
    if (car(p)->type != nt_integer) {
      _eval_error = et_type;
      free(result);
      return NULL;
    }
    result->value.integer *= car(p)->value.integer;
  }
  return result;
}

node_t *builtin_sub(node_t *args) {
  node_t *result, *p;
  if (nilp(args)) {
    _eval_error = et_arity;
    return NULL;
  }
  if (nilp(cdr(args))) {
    result = make_integer_node(0);
    p = args;
  } else {
    result = make_integer_node(car(args)->value.integer);
    p = cdr(args);
  }
  for (; !nilp(p); p=cdr(p)) {
    if (car(p)->type != nt_integer) {
      _eval_error = et_type;
      free(result);
      return NULL;
    }
    result->value.integer -= car(p)->value.integer;
  }
  return result;
} 

node_t *builtin_div(node_t *args) {
  node_t *result, *p;
  if (nilp(args)) {
    _eval_error = et_arity;
    return NULL;
  }
  if (nilp(cdr(args))) {
    result = make_integer_node(1);
    p = args;
  } else {
    result = make_integer_node(car(args)->value.integer);
    p = cdr(args);
  }
  for (; !nilp(p); p=cdr(p)) {
    if (car(p)->type != nt_integer) {
      _eval_error = et_type;
      free(result);
      return NULL;
    }
    result->value.integer /= car(p)->value.integer;
  }
  return result;
} 
