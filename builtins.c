#include "environment.h"
#include "eval.h"
#include "heap.h"
#include "lists.h"
#include "nonstdio.h"
#include "symbol.h"
#include "types.h"
#if defined(__CX16__)
#include <cx16.h>
#endif
#include <stdint.h>
#ifdef DEBUG
#include <stdio.h>
#endif
#include <stdlib.h>

static char colors[] = {144, 5,   28,  159, 156, 30,  31,  158,
                        129, 249, 150, 151, 152, 153, 154, 155};

node_t *true;

node_t *builtin_asc(node_t *args) {
  if (nilp(args) || !nilp(cdr(args))) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
    _eval_error = et_arity;
    return NULL;
  }
  if (car(args)->type != nt_symbol) {
    _eval_error = et_type;
    return NULL;
  }
  return make_integer_node(car(args)->value.symbol->string[0]);
}

node_t *builtin_chr(node_t *args) {
  char buffer[2];
  if (nilp(args) || !nilp(cdr(args))) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
    _eval_error = et_arity;
    return NULL;
  }
  if (car(args)->type != nt_integer) {
    _eval_error = et_type;
    return NULL;
  }
  buffer[0] = (char)car(args)->value.integer;
  buffer[1] = '\0';
  return make_symbol_node(buffer);
}

node_t *builtin_clear(node_t *args) {
  if (!nilp(args)) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
    _eval_error = et_arity;
    return NULL;
  }
  chrout(147);
}

node_t *builtin_color(node_t *args) {
  int8_t fg, bg;
  if (nilp(args)) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
    _eval_error = et_arity;
    return NULL;
  }
  if (car(args)->type != nt_integer) {
    _eval_error = et_type;
    return NULL;
  }
  fg = car(args)->value.integer;
  if (fg < 0 || fg > 15) {
    _eval_error = et_range;
    return NULL;
  }
  if (!nilp(cdr(args))) {
    if (!nilp(cdr(cdr(args)))) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
      _eval_error = et_arity;
      return NULL;
    }
    if (cadr(args)->type != nt_integer) {
      _eval_error = et_type;
      return NULL;
    }
    bg = cadr(args)->value.integer;
    if (bg < 0 || bg > 15) {
      _eval_error = et_range;
      return NULL;
    }
#if defined(__CX16__)
    chrout(colors[bg]);
    chrout(0x01);
#else
    *((char *)53281L) = bg;
#endif
  }
  chrout(colors[fg]);
}

node_t *builtin_banner(node_t *args) {
  builtin_color(cons(make_integer_node(1), cons(make_integer_node(0), nil)));
  chrout(147);
  putln("\nWelcome to Commander X6-Scheme.");
  putln("Type (exit) to reboot to BASIC.\n");
  return args;
}

node_t *builtin_exit(node_t *args) {
#if defined(__CX16__)
  __asm__("stz $01");
#endif
  __asm__("jmp ($fffc)");
  return args;
}

node_t *builtin_free(node_t *args) {
  node_t *result = make_integer_node(0);
  if (!nilp(args)) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
    _eval_error = et_arity;
    return NULL;
  }
  result->value.integer =
      blocks_available() * sizeof(block_t) + _heapmaxavail();
  return result;
}

node_t *builtin_car(node_t *args) {
  if (nilp(args) || !nilp(cdr(args))) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
    _eval_error = et_arity;
    return NULL;
  }

  if (nilp(car(args))) {
    return nil;
  } else if (car(args)->type != nt_pair) {
    _eval_error = et_type;
    return NULL;
  } else {
    _eval_error = et_ok;
    return caar(args);
  }
}

node_t *builtin_cdr(node_t *args) {
  if (nilp(args) || !nilp(cdr(args))) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
    _eval_error = et_arity;
    return NULL;
  }

  if (nilp(car(args))) {
    return nil;
  } else if (car(args)->type != nt_pair) {
    _eval_error = et_type;
    return NULL;
  } else {
    _eval_error = et_ok;
    return cdr(car(args));
  }
}

node_t *builtin_cons(node_t *args) {
  if (nilp(args) || (!nilp(cdr(args)) && !nilp(cdr(cdr(args))))) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
    _eval_error = et_arity;
    return NULL;
  }
  _eval_error = et_ok;
  if (nilp(cdr(args)))
    return cons(car(args), nil);
  else
    return cons(car(args), cadr(args));
}

node_t *builtin_add(node_t *args) {
  node_t *result = make_integer_node(0);
  node_t *p;
  for (p = args; !nilp(p); p = cdr(p)) {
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
  for (p = args; !nilp(p); p = cdr(p)) {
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
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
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
  for (; !nilp(p); p = cdr(p)) {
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
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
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
  for (; !nilp(p); p = cdr(p)) {
    if (car(p)->type != nt_integer) {
      _eval_error = et_type;
      free(result);
      return NULL;
    }
    result->value.integer /= car(p)->value.integer;
  }
  return result;
}

node_t *builtin_mod(node_t *args) {
  node_t *result, *p;
  if (nilp(args) || nilp(cdr(args))) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
    _eval_error = et_arity;
    return NULL;
  }
  result = make_integer_node(car(args)->value.integer);
  for (p=cdr(args); !nilp(p); p = cdr(p)) {
    if (car(p)->type != nt_integer) {
      _eval_error = et_type;
      free(result);
      return NULL;
    }
    result->value.integer %= car(p)->value.integer;
  }
  return result;
}

node_t *builtin_peek(node_t *args) {
  node_t *p;
  uint16_t addr;
  uint8_t value;
  if (nilp(args) || !nilp(cdr(args))) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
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
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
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
  p = cadr(args);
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

#if defined(__CX16__)
node_t *builtin_vpeek(node_t *args) {
  node_t *p;
  uint32_t addr;
  uint8_t value;
  if (nilp(args) || !nilp(cdr(args))) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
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
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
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
  p = cadr(args);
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
#endif

uint8_t get_byte(node_t *args) {
  node_t *p = car(args);
  uint8_t value;
  if (p->type != nt_integer) {
    _eval_error = et_type;
    return 0;
  }
  if (p->value.integer < -128 || p->value.integer > 255) {
    _eval_error = et_range;
    return 0;
  }
  value = (uint8_t)p->value.integer;
  _eval_error = et_ok;
  return value;
}

uint8_t sys_acc = 0, sys_xreg = 0, sys_yreg = 0, sys_psr = 0;
jump_t sys_jump = {76, 0x0000};

node_t *builtin_sys(node_t *args) {
  node_t *p;
  if (nilp(args)) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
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
  if (!nilp(args)) {
    sys_acc = get_byte(args);
    if (_eval_error)
      return NULL;
    args = cdr(args);
  }
  if (!nilp(args)) {
    sys_xreg = get_byte(args);
    if (_eval_error)
      return NULL;
    args = cdr(args);
  }
  if (!nilp(args)) {
    sys_yreg = get_byte(args);
    if (_eval_error)
      return NULL;
    args = cdr(args);
  }
  if (!nilp(args)) {
    sys_psr = get_byte(args);
    if (_eval_error)
      return NULL;
    args = cdr(args);
  }
  if (!nilp(args)) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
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

  p = cons(make_integer_node((long)sys_acc),
           cons(make_integer_node((long)sys_xreg),
                cons(make_integer_node((long)sys_yreg),
                     cons(make_integer_node((long)sys_psr), nil))));
  return p;
}

node_t *builtin_call(node_t *args) {
  node_t *addr, *axyp, *regs, *p;
  int16_t *reg;
  if (nilp(args)) {
    _eval_error = et_arity;
    return NULL;
  }
  if (!pairp(args)) {
    _eval_error = et_type;
    return NULL;
  }
  addr = car(args);
  if (nilp(addr)) {
    _eval_error = et_arity;
    return NULL;
  }
  if (addr->type != nt_integer) {
    _eval_error = et_type;
    return NULL;
  }
  if (addr->value.integer < -32768L || addr->value.integer > 65535L) {
    _eval_error = et_range;
    return NULL;
  }
  axyp = cadr(args);
  if (!nilp(axyp) && !pairp(axyp)) {
    _eval_error = et_type;
    return NULL;
  }
  regs = caddr(args);
  if (!pairp(regs) && !nilp(args)) {
    _eval_error = et_type;
    return NULL;
  }
  for (p=regs, reg=(int16_t *)2; !nilp(p); p=cdr(p), reg++) {
    if (car(p)->type != nt_integer) {
      _eval_error = et_type;
      return NULL;
    }
    if (car(p)->value.integer < -32768L || car(p)->value.integer >65535L) {
      _eval_error = et_range;
      return NULL;
    }
    *reg = (int16_t)car(p)->value.integer;
  }
  axyp = builtin_sys(cons(addr, axyp));
  regs = nil;
  for (reg=(int16_t *)32; reg>=0; --reg) {
    regs = cons(make_integer_node((long)*((uint16_t *)reg)), regs);
    if (0 == reg)
      break;
  }
  return(cons(axyp,regs));
}

#ifdef __CX16__
node_t *builtin_screen_mode(node_t *args) {
  return builtin_sys(cons(make_integer_node(0xff5f), args));
}
#endif


node_t *builtin_list(node_t *args) {
  return args;
}

node_t *builtin_length(node_t *args) {
  if (nilp(args) || !nilp(cdr(args))) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
    _eval_error = et_arity;
    return NULL;
  }
  if (!pairp(car(args))) {
    _eval_error = et_type;
    return NULL;
  }
  return make_integer_node(length(car(args)));
}

node_t *builtin_nilp(node_t *args) {
  if (nilp(args)) {
    _eval_error = et_arity;
    return NULL;
  }
  if (nilp(car(args))) {
    return true;
  } else {
    return nil;
  }
}

node_t *builtin_lt(node_t *args) {
  node_t *result = true;
  char first = 1;
  long value;

  for (; pairp(args) && !nilp(args); args = cdr(args)) {
    if (car(args)->type != nt_integer) {
      _eval_error = et_type;
      return NULL;
    }
    if (first) {
      value = car(args)->value.integer;
      first = 0;
    } else {
      if (value >= car(args)->value.integer) {
           result = nil;
           break;
      }
      value = car(args)->value.integer;
    }
  }
  return result;
}

node_t *builtin_le(node_t *args) {
  node_t *result = true;
  char first = 1;
  long value;

  for (; pairp(args) && !nilp(args); args = cdr(args)) {
    if (car(args)->type != nt_integer) {
      _eval_error = et_type;
      return NULL;
    }
    if (first) {
      value = car(args)->value.integer;
      first = 0;
    } else {
      if (value > car(args)->value.integer) {
           result = nil;
           break;
      }
      value = car(args)->value.integer;
    }
  }
  return result;
}

node_t *builtin_eq(node_t *args) {
  node_t *result = true;
  char first = 1;
  long value;

  for (; pairp(args) && !nilp(args); args = cdr(args)) {
    if (car(args)->type != nt_integer) {
      _eval_error = et_type;
      return NULL;
    }
    if (!first && value >= car(args)->value.integer) {
      result = nil;
      break;
    } else {
      value = car(args)->value.integer;
      first = 0;
    }
  }
  return result;
}

node_t *builtin_le(node_t *args) {
  node_t *result = true;
  char first = 1;
  long value;

  for (; pairp(args) && !nilp(args); args = cdr(args)) {
    if (car(args)->type != nt_integer) {
      _eval_error = et_type;
      return NULL;
    }
    if (!first && value > car(args)->value.integer) {
      result = nil;
      break;
    } else {
      value = car(args)->value.integer;
      first = 0;
    }
  }
  return result;
}

node_t *builtin_eq(node_t *args) {
  node_t *result = true;
  char first = 1;
  long value;

  for (; pairp(args) && !nilp(args); args = cdr(args)) {
    if (car(args)->type != nt_integer) {
      _eval_error = et_type;
      return NULL;
    }
    if (!first && value != car(args)->value.integer) {
      result = nil;
      break;
    } else {
      value = car(args)->value.integer;
      first = 0;
    }
  }
  return result;
}

node_t *builtin_ge(node_t *args) {
  node_t *result = true;
  char first = 1;
  long value;

  for (; pairp(args) && !nilp(args); args = cdr(args)) {
    if (car(args)->type != nt_integer) {
      _eval_error = et_type;
      return NULL;
    }
    if (!first && value < car(args)->value.integer) {
      result = nil;
      break;
    } else {
      value = car(args)->value.integer;
      first = 0;
    }
  }
  return result;
}

node_t *builtin_gt(node_t *args) {
  node_t *result = true;
  char first = 1;
  long value;

  for (; pairp(args) && !nilp(args); args = cdr(args)) {
    if (car(args)->type != nt_integer) {
      _eval_error = et_type;
      return NULL;
    }
    if (!first && value <= car(args)->value.integer) {
      result = nil;
      break;
    } else {
      value = car(args)->value.integer;
      first = 0;
    }
  }
  return result;
}

node_t *builtin_ge(node_t *args) {
  node_t *result = true;
  char first = 1;
  long value;

  for (; pairp(args) && !nilp(args); args = cdr(args)) {
    if (car(args)->type != nt_integer) {
      _eval_error = et_type;
      return NULL;
    }
    if (first) {
      value = car(args)->value.integer;
      first = 0;
    } else {
      if (value < car(args)->value.integer) {
           result = nil;
           break;
      }
      value = car(args)->value.integer;
    }
  }
  return result;
}

node_t *builtin_gt(node_t *args) {
  node_t *result = true;
  char first = 1;
  long value;

  for (; pairp(args) && !nilp(args); args = cdr(args)) {
    if (car(args)->type != nt_integer) {
      _eval_error = et_type;
      return NULL;
    }
    if (first) {
      value = car(args)->value.integer;
      first = 0;
    } else {
      if (value <= car(args)->value.integer) {
           result = nil;
           break;
      }
      value = car(args)->value.integer;
    }
  }
  return result;
}
node_t *builtin_apply(node_t *args) {
  if (nilp(args)) {
    _eval_error = et_arity;
    return NULL;
  }
  if (nilp(cdr(args))) {
    return apply(car(args), nil);
  } 
  if (!pairp(cadr(args))) {
    _eval_error = et_type;
    return NULL;
  }
  return apply(car(args), cadr(args));
}

static long jiffies;
node_t *builtin_jiffies(node_t *args) {
  if (!nilp(args)) {
    _eval_error = et_arity;
    return NULL;
  }
  __asm__("jsr $ffde");
  __asm__("sta %v", jiffies);
  __asm__("stx %v+1", jiffies);
  __asm__("sty %v+2", jiffies);
#ifdef __CX16__
  __asm__("stz %v+3", jiffies);
#else
  __asm__("lda #$00");
  __asm__("sta %v+3", jiffies);
#endif
  return make_integer_node(jiffies);
}
node_t *builtin_bitwise_and(node_t *args) {
  node_t *result = make_integer_node(-1);
  node_t *p;
  for (p = args; !nilp(p); p = cdr(p)) {
    if (car(p)->type != nt_integer) {
      _eval_error = et_type;
      free(result);
      return NULL;
    }
    result->value.integer &= car(p)->value.integer;
  }
  return result;
}

node_t *builtin_bitwise_ior(node_t *args) {
  node_t *result = make_integer_node(0);
  node_t *p;
  for (p = args; !nilp(p); p = cdr(p)) {
    if (car(p)->type != nt_integer) {
      _eval_error = et_type;
      free(result);
      return NULL;
    }
    result->value.integer |= car(p)->value.integer;
  }
  return result;
}

node_t *builtin_bitwise_xor(node_t *args) {
  node_t *result = make_integer_node(0);
  node_t *p;
  for (p = args; !nilp(p); p = cdr(p)) {
    if (car(p)->type != nt_integer) {
      _eval_error = et_type;
      free(result);
      return NULL;
    }
    result->value.integer ^= car(p)->value.integer;
  }
  return result;
}

node_t *builtin_bitwise_not(node_t *args) {
  if (nilp(args) || !nilp(cdr(args))) {
    _eval_error = et_arity;
    return NULL;
  }
  if (car(args)->type != nt_integer) {
    _eval_error = et_type;
    return NULL;
  }
  return make_integer_node(~car(args)->value.integer);
}

node_t *builtin_arithmetic_shift(node_t *args) {
  long integer, bit_count, result;
  if (nilp(args) || nilp(cdr(args)) || !nilp(cddr(args))) {
    _eval_error = et_arity;
    return NULL;
  }
  if (car(args)->type != nt_integer ||
      cadr(args)->type != nt_integer) {
    _eval_error = et_type;
    return NULL;
  }
  integer = car(args)->value.integer;
  bit_count = cadr(args)->value.integer;
  if (bit_count <-31 || bit_count >31) {
    result = 0;
  }
  else if (bit_count < 0) {
    result = integer >> abs(bit_count);
  } else {
    result = integer << bit_count;
  }
  return make_integer_node(result);
}

node_t *builtin_total_symbol_size(node_t *dummy) {
  node_t *result = dummy;
  return make_integer_node(total_symbol_size());
}
void load_builtins(node_t *env) {
  make_binding(env, make_symbol_node("nil"), nil);
  make_binding(env, make_symbol_node("true"), true = make_symbol_node("#t"));
  make_binding(env, make_symbol_node("#f"), nil);
  make_binding(env, make_symbol_node("false"), nil);

  make_binding(env, make_symbol_node("+"), make_builtin_node(builtin_add));
  make_binding(env, make_symbol_node("-"), make_builtin_node(builtin_sub));
  make_binding(env, make_symbol_node("*"), make_builtin_node(builtin_mul));
  make_binding(env, make_symbol_node("/"), make_builtin_node(builtin_div));
  make_binding(env, make_symbol_node("mod"), make_builtin_node(builtin_mod));
  make_binding(env, make_symbol_node("<"), make_builtin_node(builtin_lt));
  make_binding(env, make_symbol_node("<="), make_builtin_node(builtin_le));
  make_binding(env, make_symbol_node("="), make_builtin_node(builtin_eq));
  make_binding(env, make_symbol_node(">="), make_builtin_node(builtin_ge));
  make_binding(env, make_symbol_node(">"), make_builtin_node(builtin_gt));
  make_binding(env, make_symbol_node("apply"), make_builtin_node(builtin_apply));
  make_binding(env, make_symbol_node("arithmetic-shift"),
               make_builtin_node(builtin_arithmetic_shift));
  make_binding(env, make_symbol_node("banner"),
               make_builtin_node(builtin_banner));
  make_binding(env, make_symbol_node("bitwise-and"),
               make_builtin_node(builtin_bitwise_and));
  make_binding(env, make_symbol_node("bitwise-ior"),
               make_builtin_node(builtin_bitwise_ior));
  make_binding(env, make_symbol_node("bitwise-xor"),
               make_builtin_node(builtin_bitwise_xor));
  make_binding(env, make_symbol_node("bitwise-not"),
               make_builtin_node(builtin_bitwise_xor));
  make_binding(env, make_symbol_node("call"),
               make_builtin_node(builtin_call));
  make_binding(env, make_symbol_node("car"),
               make_builtin_node(builtin_car));
  make_binding(env, make_symbol_node("cdr"),
               make_builtin_node(builtin_cdr));
  make_binding(env, make_symbol_node("char->integer"),
               make_builtin_node(builtin_asc));
  make_binding(env, make_symbol_node("clear"),
               make_builtin_node(builtin_clear));
  make_binding(env, make_symbol_node("color"),
               make_builtin_node(builtin_color));
  make_binding(env, make_symbol_node("cons"),
               make_builtin_node(builtin_cons));
  make_binding(env, make_symbol_node("exit"),
               make_builtin_node(builtin_exit));
  make_binding(env, make_symbol_node("free"),
               make_builtin_node(builtin_free));
  make_binding(env, make_symbol_node("integer->char"),
               make_builtin_node(builtin_chr));
  make_binding(env, make_symbol_node("jiffies"),
               make_builtin_node(builtin_jiffies));
  make_binding(env, make_symbol_node("length"), make_builtin_node(builtin_length));
  make_binding(env, make_symbol_node("list"), make_builtin_node(builtin_list));
  make_binding(env, make_symbol_node("nil?"), make_builtin_node(builtin_nilp));
  make_binding(env, make_symbol_node("peek"),
               make_builtin_node(builtin_peek));
  make_binding(env, make_symbol_node("poke"),
               make_builtin_node(builtin_poke));
  make_binding(env, make_symbol_node("sys"),
               make_builtin_node(builtin_sys));
  make_binding(env, make_symbol_node("call"),
               make_builtin_node(builtin_call));
#if defined(__CX16__)
  make_binding(env, make_symbol_node("screen-mode"),
               make_builtin_node(builtin_screen_mode));
  make_binding(env, make_symbol_node("vpeek"),
               make_builtin_node(builtin_vpeek));
  make_binding(env, make_symbol_node("vpoke"),
               make_builtin_node(builtin_vpoke));
#endif
}
