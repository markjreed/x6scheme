#include "environment.h"
#include "eval.h"
#include "heap.h"
#include "argcheck.h"
#include "lists.h"
#include "nonstdio.h"
#include "symbol.h"
#include "types.h"
#if defined(__CX16__)
#include <cx16.h>
#endif
#include <6502.h>
#include <stdint.h>
#include <stdlib.h>
#ifdef DEBUG
#include <stdio.h>
#endif

static char colors[] = {144, 5,   28,  159, 156, 30,  31,  158,
                        129, 249, 150, 151, 152, 153, 154, 155};

node_t *true;

node_t *builtin_asc(node_t *args) {
  if (!check_args(args, "s"))
    return NULL;
  return make_integer_node(car(args)->value.symbol->string[0]);
}

node_t *builtin_chr(node_t *args) {
  char buffer[2];
  if (!check_args(args, "i"))
    return NULL;
  buffer[0] = (char)car(args)->value.integer;
  buffer[1] = '\0';
  return make_symbol_node(buffer);
}

node_t *builtin_clear(node_t *args) {
  if (!check_args(args, ""))   /* no arguments */
    return NULL;
  chrout(147);
}

node_t *builtin_color(node_t *args) {
  int8_t fg, bg;
  if (!check_args(args, "i?i"))   /* one or two integers */
    return NULL;
  fg = car(args)->value.integer;
  if (fg < 0 || fg > 15) {
    _eval_error = et_range;
    return NULL;
  }
  if (!nilp(cdr(args))) {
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
  node_t *result;
  if (!check_args(args, ""))   /* no arguments */
    return NULL;
  result = make_integer_node(0);
  result->value.integer = (long)blocks_available() * (long)sizeof(block_t)
                        + (long)__heapmaxavail();
  return result;
}

node_t *builtin_car(node_t *args) {
  if (!check_args(args, "p"))   /* one pair (nil accepted) */
    return NULL;
  if (nilp(car(args)))
    return nil;
  return caar(args);
}

node_t *builtin_cdr(node_t *args) {
  if (!check_args(args, "p"))   /* one pair (nil accepted) */
    return NULL;
  if (nilp(car(args)))
    return nil;
  return cdr(car(args));
}

node_t *builtin_cons(node_t *args) {
  if (!check_args(args, "a?a"))   /* one or two args, any type */
    return NULL;
  if (nilp(cdr(args)))
    return cons(car(args), nil);
  return cons(car(args), cadr(args));
}

node_t *builtin_abs(node_t *args) {
  node_t *result, *p;
  if (!check_args(args, "i"))   /* one integer */
    return NULL;
  result = make_integer_node(0);
  result->value.integer = abs(car(p)->value.integer);
  return result;
}

node_t *builtin_add(node_t *args) {
  node_t *result;
  node_t *p;
  if (!check_args(args, "*i"))
    return NULL;
  result = make_integer_node(0);
  for (p = args; !nilp(p); p = cdr(p))
    result->value.integer += car(p)->value.integer;
  return result;
}

node_t *builtin_mul(node_t *args) {
  node_t *result, *p;
  if (!check_args(args, "*i"))   /* zero or more integers */
    return NULL;
  result = make_integer_node(1);
  for (p = args; !nilp(p); p = cdr(p))
    result->value.integer *= car(p)->value.integer;
  return result;
}

node_t *builtin_sub(node_t *args) {
  node_t *result, *p;
  if (!check_args(args, "i*i"))   /* one or more integers */
    return NULL;
  if (nilp(cdr(args))) {
    result = make_integer_node(0);
    p = args;
  } else {
    result = make_integer_node(car(args)->value.integer);
    p = cdr(args);
  }
  for (; !nilp(p); p = cdr(p))
    result->value.integer -= car(p)->value.integer;
  return result;
}

node_t *builtin_div(node_t *args) {
  node_t *result, *p;
  if (!check_args(args, "i*i"))   /* one or more integers */
    return NULL;
  if (nilp(cdr(args))) {
    result = make_integer_node(1);
    p = args;
  } else {
    result = make_integer_node(car(args)->value.integer);
    p = cdr(args);
  }
  for (; !nilp(p); p = cdr(p))
    result->value.integer /= car(p)->value.integer;
  return result;
}

node_t *builtin_mod(node_t *args) {
  node_t *result, *p;
  if (!check_args(args, "ii*i"))   /* two or more integers */
    return NULL;
  result = make_integer_node(car(args)->value.integer);
  for (p = cdr(args); !nilp(p); p = cdr(p))
    result->value.integer %= car(p)->value.integer;
  return result;
}

node_t *builtin_peek(node_t *args) {
  node_t *p;
  uint16_t addr;
  uint8_t value;
  if (!check_args(args, "i"))   /* one integer (address) */
    return NULL;
  p = car(args);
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
  if (!check_args(args, "ii"))   /* address, value */
    return NULL;
  p = car(args);
  if (p->value.integer < -32768L || p->value.integer > 65535L) {
    _eval_error = et_range;
    return NULL;
  }
  addr = p->value.integer;
  p = cadr(args);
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
  if (!check_args(args, "i"))   /* one integer (VERA address) */
    return NULL;
  p = car(args);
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
  if (!check_args(args, "ii"))   /* VERA address, value */
    return NULL;
  p = car(args);
  if (p->value.integer < 0 || p->value.integer > 0x1ffffL) {
    _eval_error = et_range;
    return NULL;
  }
  addr = p->value.integer;
  p = cadr(args);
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

/*
 * (sys addr [a [x [y [flags]]]])
 *
 * Call an arbitrary machine-code address with the CPU registers and flags
 * set from the (optional) arguments, and return a list of the register and
 * flag values on return: (a x y flags).
 *
 * Uses cc65's library routine _sys() (from <6502.h>) instead of a
 * hand-rolled inline-asm trampoline.  _sys handles the calling convention
 * correctly: it preserves the special B/unused status bits, restores a
 * clean flag state afterwards, and is the same mechanism cc65's own runtime
 * uses to call machine-code routines.  The hand-rolled plp/php trampoline
 * was the source of the register/flag corruption on return.
 */
node_t *builtin_sys(node_t *args) {
  node_t *p;
  struct regs r;

  /* At least the address; up to 4 more register/flag bytes.
     All must be integers. The per-byte range is checked by get_byte. */
  if (!check_args(args, "i*i"))
    return NULL;
  p = car(args);
  if (p->value.integer < -32768L || p->value.integer > 0xffffL) {
    _eval_error = et_range;
    return NULL;
  }

  /* Clean defaults each call: flags = 0 => interrupts on, decimal off. */
  r.a = 0;
  r.x = 0;
  r.y = 0;
  r.flags = 0;
  r.pc = (unsigned)(p->value.integer & 0xffffL);

  args = cdr(args);
  if (!nilp(args)) {
    r.a = get_byte(args);
    if (_eval_error) return NULL;
    args = cdr(args);
  }
  if (!nilp(args)) {
    r.x = get_byte(args);
    if (_eval_error) return NULL;
    args = cdr(args);
  }
  if (!nilp(args)) {
    r.y = get_byte(args);
    if (_eval_error) return NULL;
    args = cdr(args);
  }
  if (!nilp(args)) {
    r.flags = get_byte(args);
    if (_eval_error) return NULL;
    args = cdr(args);
  }
  if (!nilp(args)) {
#ifdef DEBUG
printf("arity error %s:%d", __FILE__, __LINE__);
#endif
    _eval_error = et_arity;
    return NULL;
  }

  _sys(&r);  /* call r.pc with A/X/Y/flags; results written back into r */

  p = cons(make_integer_node((long)r.a),
           cons(make_integer_node((long)r.x),
                cons(make_integer_node((long)r.y),
                     cons(make_integer_node((long)r.flags), nil))));
  return p;
}

node_t *builtin_call(node_t *args) {
  node_t *addr, *axyp, *regs, *p;
  int16_t *reg;
  /* addr (integer), optional A/X/Y/P list, optional zero-page reg list */
  if (!check_args(args, "i?p?p"))
    return NULL;
  addr = car(args);
  if (addr->value.integer < -32768L || addr->value.integer > 65535L) {
    _eval_error = et_range;
    return NULL;
  }
  axyp = cadr(args);
  regs = caddr(args);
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
  for (reg=(int16_t *)32; ; --reg) {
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
  if (!check_args(args, "p"))   /* one list */
    return NULL;
  return make_integer_node(length(car(args)));
}

node_t *builtin_nilp(node_t *args) {
  if (!check_args(args, "a"))   /* one argument, any type */
    return NULL;
  return nilp(car(args)) ? true : nil;
}

/* Comparison modes for the shared comparator. */
#define CMP_LT 0
#define CMP_LE 1
#define CMP_EQ 2
#define CMP_GE 3
#define CMP_GT 4

/*
 * Shared chained comparator for < <= = >= >.  A result is true iff every
 * adjacent pair satisfies the relation (e.g. (< 1 2 3) => true).
 * One function serves all five operators, saving program space.
 */
static node_t *compare(node_t *args, char mode) {
  char first = 1;
  long prev = 0, cur;
  char ok;

  if (!check_args(args, "*i"))   /* zero or more integers */
    return NULL;

  for (; !nilp(args); args = cdr(args)) {
    cur = car(args)->value.integer;
    if (!first) {
      switch (mode) {
      case CMP_LT: ok = prev <  cur; break;
      case CMP_LE: ok = prev <= cur; break;
      case CMP_EQ: ok = prev == cur; break;
      case CMP_GE: ok = prev >= cur; break;
      default:     ok = prev >  cur; break;  /* CMP_GT */
      }
      if (!ok)
        return nil;
    }
    prev = cur;
    first = 0;
  }
  return true;
}

node_t *builtin_lt(node_t *args) { return compare(args, CMP_LT); }
node_t *builtin_le(node_t *args) { return compare(args, CMP_LE); }
node_t *builtin_eq(node_t *args) { return compare(args, CMP_EQ); }
node_t *builtin_ge(node_t *args) { return compare(args, CMP_GE); }
node_t *builtin_gt(node_t *args) { return compare(args, CMP_GT); }

node_t *builtin_apply(node_t *args) {
  if (!check_args(args, "a?p"))   /* function, optional arg-list */
    return NULL;
  if (nilp(cdr(args)))
    return apply(car(args), nil);
  return apply(car(args), cadr(args));
}

static long jiffies;
node_t *builtin_jiffies(node_t *args) {
  if (!check_args(args, ""))   /* no arguments */
    return NULL;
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
/* Bitwise fold modes for the shared reducer. */
#define BIT_AND 0
#define BIT_IOR 1
#define BIT_XOR 2

/* Shared variadic bitwise reducer for and/ior/xor. */
static node_t *bitwise(node_t *args, char mode) {
  node_t *result, *p;
  if (!check_args(args, "*i"))   /* zero or more integers */
    return NULL;
  result = make_integer_node(mode == BIT_AND ? -1 : 0);
  for (p = args; !nilp(p); p = cdr(p)) {
    switch (mode) {
    case BIT_AND: result->value.integer &= car(p)->value.integer; break;
    case BIT_IOR: result->value.integer |= car(p)->value.integer; break;
    default:      result->value.integer ^= car(p)->value.integer; break;
    }
  }
  return result;
}

node_t *builtin_bitwise_and(node_t *args) { return bitwise(args, BIT_AND); }
node_t *builtin_bitwise_ior(node_t *args) { return bitwise(args, BIT_IOR); }

node_t *builtin_bitwise_xor(node_t *args) { return bitwise(args, BIT_XOR); }

node_t *builtin_bitwise_not(node_t *args) {
  if (!check_args(args, "i"))
    return NULL;
  return make_integer_node(~car(args)->value.integer);
}

/* Simple abs implementation for 6502 (no stdlib.h guarantee) */
static long my_abs(long x) { return x < 0 ? -x : x; }

node_t *builtin_arithmetic_shift(node_t *args) {
  long integer, bit_count, result;
  if (!check_args(args, "ii"))
    return NULL;
  integer = car(args)->value.integer;
  bit_count = cadr(args)->value.integer;
  if (bit_count <-31 || bit_count >31) {
    result = 0;
  }
  else if (bit_count < 0) {
    result = integer >> my_abs(bit_count);
  } else {
    result = integer << bit_count;
  }
  return make_integer_node(result);
}

node_t *builtin_total_symbol_size(node_t *dummy) {
  node_t *result = dummy;
  return make_integer_node(total_symbol_size());
}
/*
 * Builtin registration table.
 *
 * Each entry costs ZERO node-heap blocks: the name/function pair is stored
 * in the interned symbol itself (symbol_t.builtin), not as an environment
 * binding.  Adding a builtin = one line here + the function.  The table is
 * const, so it lives in program/ROM space, not the scarce $A000 heap.
 */
typedef struct {
  const char *name;
  function_t  fn;
} builtin_reg_t;

static const builtin_reg_t builtin_table[] = {
  { "+", builtin_add },
  { "-", builtin_sub },
  { "*", builtin_mul },
  { "/", builtin_div },
  { "mod", builtin_mod },
  { "<", builtin_lt },
  { "<=", builtin_le },
  { "=", builtin_eq },
  { ">=", builtin_ge },
  { ">", builtin_gt },
  { "abs", builtin_abs },
  { "apply", builtin_apply },
  { "arithmetic-shift", builtin_arithmetic_shift },
  { "banner", builtin_banner },
  { "bitwise-and", builtin_bitwise_and },
  { "bitwise-ior", builtin_bitwise_ior },
  { "bitwise-xor", builtin_bitwise_xor },
  { "bitwise-not", builtin_bitwise_not },
  { "call", builtin_call },
  { "car", builtin_car },
  { "cdr", builtin_cdr },
  { "char->integer", builtin_asc },
  { "clear", builtin_clear },
  { "color", builtin_color },
  { "cons", builtin_cons },
  { "exit", builtin_exit },
  { "free", builtin_free },
  { "integer->char", builtin_chr },
  { "jiffies", builtin_jiffies },
  { "length", builtin_length },
  { "list", builtin_list },
  { "nil?", builtin_nilp },
  { "peek", builtin_peek },
  { "poke", builtin_poke },
  { "sys", builtin_sys },
#if defined(__CX16__)
  { "screen-mode", builtin_screen_mode },
  { "vpeek", builtin_vpeek },
  { "vpoke", builtin_vpoke },
#endif
  { 0, 0 }
};

void load_builtins(node_t *env) {
  const builtin_reg_t *b;

  /* Value constants still live as ordinary environment bindings
     (a handful of nodes; these are data, not functions). */
  make_binding(env, make_symbol_node("nil"), nil);
  make_binding(env, make_symbol_node("true"), true = make_symbol_node("#t"));
  make_binding(env, make_symbol_node("#f"), nil);
  make_binding(env, make_symbol_node("false"), nil);

  /* Functions are registered on their symbols — zero heap nodes. */
  for (b = builtin_table; b->name; ++b)
    intern_builtin(b->name, b->fn);
}
