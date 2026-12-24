/*
 * Numbers: 16-bit integer and float arithmetic, comparison, eqv?.
 * Moved out of builtins.c so it builds on the host too (builtins.c needs
 * the X16's headers), and the float tests can exercise it.
 */
#include "argcheck.h"
#include "eval.h"
#include "fp.h"
#include "lists.h"
#include "numbers.h"
#include "types.h"
#include <string.h>
/*
 * 16-bit integer arithmetic with overflow detection. Each helper computes
 * *r and returns 1, or returns 0 (and sets et_range) if the true result
 * doesn't fit in integer_t. Only 16-bit operations are used, so none of
 * cc65's 32-bit runtime is linked.
 */
static char overflow(void) {
  _eval_error = et_range;
  return 0;
}

static char int_add(integer_t a, integer_t b, integer_t *r) {
  integer_t s = (integer_t)((uint16_t)a + (uint16_t)b);
  if (((a ^ s) & (b ^ s)) < 0)       /* both operands' signs differ from s */
    return overflow();
  *r = s;
  return 1;
}

static char int_sub(integer_t a, integer_t b, integer_t *r) {
  integer_t d = (integer_t)((uint16_t)a - (uint16_t)b);
  if (((a ^ b) & (a ^ d)) < 0)       /* signs differ and the result flipped */
    return overflow();
  *r = d;
  return 1;
}

static char int_mul(integer_t a, integer_t b, integer_t *r) {
  uint16_t ua = a < 0 ? 0u - (uint16_t)a : (uint16_t)a;
  uint16_t ub = b < 0 ? 0u - (uint16_t)b : (uint16_t)b;
  char neg = (a < 0) != (b < 0);
  uint16_t limit = neg ? 0x8000u : 0x7FFFu;
  if (ub && ua > limit / ub)
    return overflow();
  *r = (integer_t)(neg ? 0u - ua * ub : ua * ub);
  return 1;
}

/* Truncating division, as in C. Division by zero and MIN / -1 (whose
   result doesn't fit) are range errors. */
static char int_div(integer_t a, integer_t b, integer_t *r) {
  if (b == 0 || (b == -1 && a == INTEGER_MIN))
    return overflow();
  *r = a / b;
  return 1;
}

/* Remainder after truncating division: takes the sign of a, as C's %
   does. (remainder -7 2) is -1. */
static char int_remainder(integer_t a, integer_t b, integer_t *r) {
  if (b == 0)
    return overflow();
  *r = b == -1 ? 0 : a % b;          /* MIN % -1 is undefined in C */
  return 1;
}
/* Remainder after floor division: takes the sign of b. (modulo -7 2) is
   1. Differs from remainder only when the signs differ and it's nonzero;
   the adjusted result is between remainder and b, so it can't overflow. */
static char int_modulo(integer_t a, integer_t b, integer_t *r) {
  if (!int_remainder(a, b, r))
    return 0;
  if (*r && ((*r < 0) != (b < 0)))
    *r += b;
  return 1;
}

/* (abs x): an integer stays an integer, a float a float; -32768, whose
   absolute value doesn't fit, becomes the float 32768. */
node_t *builtin_abs(node_t *args) {
  node_t *x;
  if (!check_args(args, "n"))   /* one number */
    return NULL;
  x = car(args);
  if (x->type == nt_integer && x->value.integer != INTEGER_MIN)
    return x->value.integer < 0 ? make_integer_node(-x->value.integer) : x;
  if (fp_load_node(x) || fp_abs())
    return NULL;
  return make_float_node();
}

/*
 * + - * / share one function. If every argument is an integer the result
 * is an integer (overflow is "Value out of range"), except that a division
 * that doesn't come out even makes the whole result a float: (/ 7 2) is
 * 3.5, (/ 6 2) is 3. Any float argument makes a float result. (- a) and
 * (/ a) apply to 0 - a and 1 / a; (+) is 0 and (*) is 1.
 */
static node_t *arith(node_t *args, char op) {
  unsigned char mem[FP_SIZE];
  node_t *p;
  integer_t acc, v;
  char odd = op == FP_SUB || op == FP_DIV;    /* the left folds */
  char flt = 0;
  /* One pass checks the types (numbers only) and looks for a float;
     cheaper than check_args plus a second scan, on the integer path that
     nearly all arithmetic takes. */
  for (p = args; !nilp(p); p = cdr(p)) {
    if (car(p)->type == nt_float)
      flt = 1;
    else if (car(p)->type != nt_integer)
      goto type;
  }
  if (odd && nilp(args)) {                    /* - and / need an argument */
    _eval_error = et_arity;
    return NULL;
  }
  if (flt)
    goto floats;
  /* all integers */
  p = args;
  acc = op >= FP_MUL;                         /* identity: 0 or 1 */
  if (odd && !nilp(cdr(args))) {
    acc = car(args)->value.integer;
    p = cdr(args);
  }
  for (; !nilp(p); p = cdr(p)) {
    v = car(p)->value.integer;
    switch (op) {
    case FP_ADD: if (!int_add(acc, v, &acc)) goto promote; break;
    case FP_SUB: if (!int_sub(acc, v, &acc)) goto promote; break;
    case FP_MUL: if (!int_mul(acc, v, &acc)) goto promote; break;
    default:
      if (v && acc % v)
        goto floats;                          /* inexact: a float result */
      if (!int_div(acc, v, &acc)) goto promote;
    }
  }
  return make_integer_node(acc);
promote:
  /* EXPERIMENT: integer overflow redoes the whole fold in floats
     (x/0 fails there too) */
  _eval_error = et_ok;
floats:
  /* the same fold in the floating-point accumulator */
  p = args;
  if (odd && !nilp(cdr(args))) {
    if (fp_load_node(car(args)))
      goto range;
    p = cdr(args);
  } else if (fp_from_int(op >= FP_MUL)) {
    goto range;
  }
  for (; !nilp(p); p = cdr(p))
    if (fp_store(mem) || fp_load_node(car(p)) || fp_op(op, mem))
      goto range;                             /* overflow, x/0 */
  return make_float_node();
range:
  _eval_error = et_range;
  return NULL;
type:
  _eval_error = et_type;
  return NULL;
}
node_t *builtin_add(node_t *args) { return arith(args, FP_ADD); }
node_t *builtin_sub(node_t *args) { return arith(args, FP_SUB); }
node_t *builtin_mul(node_t *args) { return arith(args, FP_MUL); }
node_t *builtin_div(node_t *args) { return arith(args, FP_DIV); }
/* Apply op to exactly two integer arguments. */
static node_t *int_op2(node_t *args,
                       char (*op)(integer_t, integer_t, integer_t *)) {
  integer_t r;
  if (!check_args(args, "ii"))   /* exactly two integers */
    return NULL;
  if (!op(car(args)->value.integer, cadr(args)->value.integer, &r))
    return NULL;
  return make_integer_node(r);
}
/* (quotient a b): integer division, truncating toward zero. Same as / on
   two integers today; / will return a float for an inexact result once
   floats exist, and quotient stays integer. (remainder a b) is the
   matching remainder (sign of a), (modulo a b) the floor-division
   remainder (sign of b), as in R7RS. */
node_t *builtin_quotient(node_t *args) { return int_op2(args, int_div); }
node_t *builtin_remainder(node_t *args) { return int_op2(args, int_remainder); }
node_t *builtin_modulo(node_t *args) { return int_op2(args, int_modulo); }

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
  unsigned char mem[FP_SIZE];
  node_t *prev = (node_t *)0, *cur;
  signed char d;                 /* sign of prev - cur */
  char ok;
  if (!check_args(args, "*n"))   /* zero or more numbers */
    return NULL;
  for (; !nilp(args); args = cdr(args), prev = cur) {
    cur = car(args);
    if (!prev)
      continue;
    if (prev->type == nt_integer && cur->type == nt_integer) {
      d = prev->value.integer < cur->value.integer ? -1
        : prev->value.integer > cur->value.integer;
    } else {                     /* a float: compare in the accumulator */
      fp_load_node(cur);
      fp_store(mem);
      fp_load_node(prev);
      d = fp_compare(mem);       /* sign of FACC - MEM = prev - cur */
    }
    switch (mode) {
    case CMP_LT: ok = d <  0; break;
    case CMP_LE: ok = d <= 0; break;
    case CMP_EQ: ok = d == 0; break;
    case CMP_GE: ok = d >= 0; break;
    default:     ok = d >  0; break;  /* CMP_GT */
    }
    if (!ok)
      return nil;
  }
  return true;
}

node_t *builtin_lt(node_t *args) { return compare(args, CMP_LT); }
node_t *builtin_le(node_t *args) { return compare(args, CMP_LE); }
node_t *builtin_eq(node_t *args) { return compare(args, CMP_EQ); }
node_t *builtin_ge(node_t *args) { return compare(args, CMP_GE); }
node_t *builtin_gt(node_t *args) { return compare(args, CMP_GT); }

/*
 * (eq? a b), also registered as eqv?. Values with identity (pairs,
 * closures, macros) are the same only if they're the same object. So are
 * symbols, nil and the unspecified value, which each have exactly one node
 * (a symbol's node is embedded in its symbol_t). Integers and builtins
 * compare by value, because they're boxed in fresh nodes: every integer
 * is a new node, and a builtin used as a value gets a new node each time.
 * Floats compare by value too (the same packed bytes), and only with
 * floats: (eqv? 2 2.0) is false, while (= 2 2.0) is true.
 */
node_t *builtin_eqp(node_t *args) {
  node_t *a, *b;
  char same;
  if (!check_args(args, "aa"))   /* exactly two arguments */
    return NULL;
  a = car(args);
  b = cadr(args);
  if (a == b)
    return true;
  if (a->type != b->type)
    return nil;
  switch (a->type) {
  case nt_integer: same = a->value.integer == b->value.integer;   break;
  case nt_builtin: same = a->value.function == b->value.function; break;
  case nt_float: {               /* the same packed bytes, the same number */
    unsigned char ma[FP_SIZE], mb[FP_SIZE];
    float_bytes(a, ma);
    float_bytes(b, mb);
    same = !memcmp(ma, mb, FP_SIZE);
    break;
  }
  default:         same = 0;                     /* distinct objects */
  }
  return same ? true : nil;
}

/*
 * Number predicates, exactness, rounding and the math functions.
 *
 * Integers are exact and floats inexact. There are no rationals, so (exact
 * 2.5) is an error ("Wrong argument type"); (exact 40000.) is "Value out
 * of range", as exact integers are 16-bit. The rounding functions keep a
 * float a float, as R7RS says: (floor 2.5) is the float 2, which prints as
 * 2 and works wherever an integer is wanted. An integer stays itself.
 */
/* The type predicates share one function: mode is which test to make. */
#define TY_NUMBER 0
#define TY_INTEGER 1
#define TY_EXACT 2
#define TY_INEXACT 3
static node_t *typep(node_t *args, char mode) {
  unsigned char m[FP_SIZE];
  char t;
  if (!check_args(args, mode >= TY_EXACT ? "n" : "a"))
    return NULL;
  t = car(args)->type;
  if (mode == TY_EXACT)
    return t == nt_integer ? true : nil;
  if (mode == TY_INEXACT)
    return t == nt_float ? true : nil;
  if (t != nt_integer && t != nt_float)
    return nil;                       /* not a number */
  if (mode == TY_NUMBER || t == nt_integer)
    return true;
  /* integer? of a float: floor(x) = x */
  if (fp_load_node(car(args)) || fp_store(m) || fp_func(FP_INT))
    return nil;
  return fp_compare(m) == 0 ? true : nil;
}
node_t *builtin_numberp(node_t *args) { return typep(args, TY_NUMBER); }
node_t *builtin_integerp(node_t *args) { return typep(args, TY_INTEGER); }
node_t *builtin_exactp(node_t *args) { return typep(args, TY_EXACT); }
node_t *builtin_inexactp(node_t *args) { return typep(args, TY_INEXACT); }
/* check_args with spec i already turns a whole float into an integer, and
   rejects a fraction or a value that doesn't fit. */
node_t *builtin_exact(node_t *args) {
  if (!check_args(args, "i"))
    return NULL;
  return car(args);
}
/* (floor x): an integer is itself; a float rounds down, staying a float,
   as R7RS says. The rest of the rounding functions are in math.scm. */
node_t *builtin_floor(node_t *args) {
  if (!check_args(args, "n"))
    return NULL;
  if (car(args)->type == nt_integer)
    return car(args);
  if (fp_load_node(car(args)) || fp_func(FP_INT)) {
    _eval_error = et_range;
    return NULL;
  }
  return make_float_node();
}
/* (fp-func code x): the ROM math function number code (0 floor, 1 sqrt,
   2 exp, 3 log, 4 sin, 5 cos, 6 tan, 7 atan) of the number x, always as a
   float. math.scm builds the usual names on this. The ROM's "illegal
   quantity" (the log of zero or less, the root of a negative number) and
   overflow are "Value out of range". */
node_t *builtin_fp_func(node_t *args) {
  if (!check_args(args, "in"))
    return NULL;
  if (car(args)->value.integer < FP_INT || car(args)->value.integer > FP_ATN ||
      fp_load_node(cadr(args)) || fp_func((char)car(args)->value.integer)) {
    _eval_error = et_range;
    return NULL;
  }
  return make_float_node();
}
