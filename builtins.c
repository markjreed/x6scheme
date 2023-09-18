#include "eval.h"
#include "lists.h"
#include "types.h"
#include <cx16.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

node_t *builtin_free(node_t *args) {
  node_t *result = make_integer_node(0);
  if (!nilp(args)) {
    _eval_error = et_arity;
    return NULL;
  }
  result->value.integer = _heapmaxavail();
  return result;
}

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

node_t *builtin_peek(node_t *args) {
  node_t *p;
  uint16_t addr;
  uint8_t value;
  if (nilp(args) || !nilp(cdr(args))) {
    _eval_error = et_arity;
    return NULL;
  }
  p = car(args);
  if (p->type != nt_integer) {
    _eval_error = et_type;
    return NULL;
  }
  if (p->value.integer < -32768L || p->value.integer > 65535L) {
    _eval_error = et_range;
    return NULL;
  }
  if (p->value.integer < 0) {
    addr = p->value.integer + 65536L;
  } else {
    addr = p->value.integer;
  }
  value = *(uint8_t *)addr;
  return make_integer_node((long)value);
}

node_t *builtin_poke(node_t *args) {
  node_t *p;
  uint16_t addr;
  uint8_t old, new;
  if (nilp(args) || nilp(cdr(args)) || !nilp(cdr(cdr(args)))) {
    _eval_error = et_arity;
    return NULL;
  }
  p = car(args);
  if (p->type != nt_integer) {
    _eval_error = et_type;
    return NULL;
  }
  if (p->value.integer < -32768L || p->value.integer > 65535L) {
    _eval_error = et_range;
    return NULL;
  }
  addr = p->value.integer;
  p = car(cdr(args));
  if (p->type != nt_integer) {
    _eval_error = et_type;
    return NULL;
  }
  if (p->value.integer < -128 || p->value.integer > 255) {
    _eval_error = et_range;
    return NULL;
  }
  if (p->value.integer < 0) {
    new = p->value.integer + 256;
  } else {
    new = p->value.integer;
  }
  old = *(uint8_t *)addr;
  *(uint8_t *)addr = new;
  p->value.integer = old;
  return p;
}

node_t *builtin_vpeek(node_t *args) {
  node_t *p;
  uint32_t addr;
  uint8_t value;
  if (nilp(args) || !nilp(cdr(args))) {
    _eval_error = et_arity;
    return NULL;
  }
  p = car(args);
  if (p->type != nt_integer) {
    _eval_error = et_type;
    return NULL;
  }
  addr = p->value.integer;
  if (addr > 0x1ffffL) {
    _eval_error = et_range;
    return NULL;
  }
  value = vpeek(addr);
  return make_integer_node((long)value);
}

node_t *builtin_vpoke(node_t *args) {
  node_t *p;
  uint32_t addr;
  uint8_t old, new;
  if (nilp(args) || nilp(cdr(args)) || !nilp(cdr(cdr(args)))) {
    _eval_error = et_arity;
    return NULL;
  }
  p = car(args);
  if (p->type != nt_integer) {
    _eval_error = et_type;
    return NULL;
  }
  if (p->value.integer < 0 || p->value.integer > 0x1ffffL) {
    _eval_error = et_range;
    return NULL;
  }
  addr = p->value.integer;
  p = car(cdr(args));
  if (p->type != nt_integer) {
    _eval_error = et_type;
    return NULL;
  }
  if (p->value.integer < -128 || p->value.integer > 255) {
    _eval_error = et_range;
    return NULL;
  }
  if (p->value.integer < 0) {
    new = p->value.integer + 256;
  } else {
    new = p->value.integer;
  }
  old = vpeek(addr);
  vpoke(new, addr);
  p->value.integer = old;
  return p;
}

uint8_t get_byte(node_t *args) {
  node_t *p = car(args);
  uint8_t value;
  if (p->type != nt_integer) {
    _eval_error = et_type;
    return 0;
  }
  if (p->value.integer < -128 || p->value.integer >255) {
    _eval_error = et_range;
    return 0;
  }
  value = (uint8_t) p->value.integer;
  _eval_error = et_ok;
  return value;
}

uint8_t sys_acc=0, sys_xreg=0, sys_yreg=0, sys_psr=0;
jump_t sys_jump = { 76, 0x0000 };

node_t *builtin_sys(node_t *args) {
  node_t *p;
  if (nilp(args)) {
    _eval_error = et_arity;
    return NULL;
  }
  p = car(args);
  if (p->type != nt_integer) {
    _eval_error = et_type;
    return NULL;
  }
  if (p->value.integer < -32768L || p->value.integer > 0xffffL) {
    _eval_error = et_range;
    return NULL;
  }
  sys_jump.address = p->value.integer;
  args = cdr(args);
  if  (!nilp(args)) {
    sys_acc = get_byte(args);
    if (_eval_error)
      return NULL;
    args = cdr(args);
  }
  if  (!nilp(args)) {
    sys_xreg = get_byte(args);
    if (_eval_error)
      return NULL;
    args = cdr(args);
  }
  if  (!nilp(args)) {
    sys_yreg = get_byte(args);
    if (_eval_error)
      return NULL;
    args = cdr(args);
  }
  if  (!nilp(args)) {
    sys_psr = get_byte(args);
    if (_eval_error)
      return NULL;
    args = cdr(args);
  }
  if (!nilp(args)) {
    _eval_error = et_arity;
    return NULL;
  }
  __asm__("lda %v", sys_psr);
  __asm__("pha");
  __asm__("lda %v", sys_acc);
  __asm__("ldx %v", sys_xreg);
  __asm__("ldy %v", sys_yreg);
  __asm__("plp");
  __asm__("jsr %v", sys_jump);
  __asm__("php");
  __asm__("sta %v", sys_acc);
  __asm__("stx %v", sys_xreg);
  __asm__("sty %v", sys_yreg);
  __asm__("pla");
  __asm__("sta %v", sys_psr);
  return cons(make_integer_node(sys_acc),
          cons(make_integer_node(sys_xreg), 
           cons(make_integer_node(sys_yreg),
             cons(make_integer_node(sys_psr), nil))));
}
