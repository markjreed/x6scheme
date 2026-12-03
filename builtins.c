#include "environment.h"
#include "eval.h"
#include "heap.h"
#include "argcheck.h"
#include "lists.h"
#include "nonstdio.h"
#include "read.h"
#include "symbol.h"
#include "types.h"
#if defined(__CX16__)
#include <cx16.h>
#endif
#include <6502.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifdef DEBUG
#include <stdio.h>
#endif

/* KERNAL color control codes, indexed by color number 0-15. */
static char colors[] = {144, 5,   28,  159, 156, 30,  31,  158,
                        129, 149, 150, 151, 152, 153, 154, 155};

node_t *true;

node_t *builtin_asc(node_t *args) {
  if (!check_args(args, "s"))
    return NULL;
  return make_integer_node(sym_name(car(args))[0]);
}

node_t *builtin_chr(node_t *args) {
  char buffer[2];
  if (!check_args(args, "i"))
    return NULL;
  buffer[0] = (char)car(args)->value.integer;
  buffer[1] = '\0';
  return make_symbol_node(buffer);
}

node_t *builtin_chrout(node_t *args) {
  integer_t ch;
  if (!check_args(args, "i"))
    return NULL;
  ch = car(args)->value.integer;
  if (ch < -128 || ch > 255) {
    _eval_error = et_range;
    return NULL;
  }
  chrout(ch);
  return unspecified;
}

/* (display x) prints x for humans: symbols as their raw names, with no
   |...| quoting and no newline. */
node_t *builtin_display(node_t *args) {
  if (!check_args(args, "a"))
    return NULL;
  display_node(car(args));
  return unspecified;
}

/* (newline) starts a new output line. */
node_t *builtin_newline(node_t *args) {
  if (!check_args(args, ""))
    return NULL;
  chrout('\n');
  return unspecified;
}

/* (void arg...) returns the unspecified value, which the REPL doesn't
   print. Its arguments are evaluated as usual (it's an ordinary function)
   and discarded, so (void (set! x 5)) runs for effect quietly. */
node_t *builtin_void(node_t *args) {
  (void)args;
  return unspecified;
}

node_t *builtin_clear(node_t *args) {
  if (!check_args(args, ""))   /* no arguments */
    return NULL;
  chrout(147);
  return make_integer_node(147);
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
  return unspecified;
}

#ifndef X6_VERSION
#define X6_VERSION "unknown"
#endif

/* (version) => (major minor patch), e.g. (0 0 3). The full version string
   (which may carry a git "-N-gHASH-dirty" suffix) is shown in the banner. */
node_t *builtin_version(node_t *args) {
  const char *p = X6_VERSION;
  integer_t part[3];
  signed char i;
  char n = 0;
  node_t *list = nil;
  node_t *num, *next;
  if (!check_args(args, ""))   /* no arguments */
    return NULL;
  part[0] = part[1] = part[2] = 0;
  while (n < 3 && *p >= '0' && *p <= '9') {
    while (*p >= '0' && *p <= '9')
      part[(int)n] = part[(int)n] * 10 + (*p++ - '0');
    n++;
    if (*p != '.')
      break;
    p++;
  }
  /* Build back to front, rooting the partial list and the new integer
     across each allocation so an emergency GC can't sweep them. */
  for (i = 2; i >= 0; --i) {
    gc_push_root(list);
    num = make_integer_node(part[(int)i]);
    gc_push_root(num);
    next = cons(num, list);
    gc_pop_root();
    gc_pop_root();
    list = next;
  }
  return list;
}

/* (gensym) => a fresh uninterned symbol, for macro temporaries. */
node_t *builtin_gensym(node_t *args) {
  if (!check_args(args, ""))   /* no arguments */
    return NULL;
  return symbol_node(gensym());
}

/*
 * Lisp 1.5-style explode / implode. As elsewhere in this interpreter, a
 * "character" is a one-character symbol (see integer->char, char->integer).
 */
#define IMPLODE_MAX 128
/* static: large auto arrays misbehave under some cc65 builds */
static char atom_text[IMPLODE_MAX];

/* (explode ATOM) => list of one-character symbols making up ATOM's print
   name. An integer is exploded by its decimal text: (explode 123) gives
   (|1| |2| |3|), (explode -5) gives (- |5|). */
node_t *builtin_explode(node_t *args) {
  const char *text;
  char one[2];
  int i;
  node_t *list = nil;
  node_t *ch, *next;
  if (!check_args(args, "a"))   /* exactly one argument of any type */
    return NULL;
  if (car(args)->type == nt_symbol) {
    text = sym_name(car(args));
  } else if (car(args)->type == nt_integer) {
    text = int_to_text(car(args)->value.integer, atom_text);
  } else {
    _eval_error = et_type;
    return NULL;
  }
  /* Build back to front, rooting the partial list and the new symbol node
     across each allocation so an emergency GC can't sweep them. */
  for (i = (int)strlen(text) - 1; i >= 0; --i) {
    one[0] = text[i];
    one[1] = '\0';
    gc_push_root(list);
    ch = make_symbol_node(one);
    gc_push_root(ch);
    next = cons(ch, list);
    gc_pop_root();
    gc_pop_root();
    list = next;
  }
  return list;
}

/* Concatenate the names of the list's elements into atom_text: symbols
   (of any length) by name, integers by their decimal text. Returns the
   length, or -1 with _eval_error set (et_type for a non-list or another
   kind of element, et_range past IMPLODE_MAX-1 characters). */
static int implode_text(node_t *args) {
  node_t *p, *e;
  const char *s;
  char num[7];
  int len = 0, n;
  if (!check_args(args, "p"))   /* one list (nil accepted) */
    return -1;
  p = car(args);
  if (!listp(p)) {
    _eval_error = et_type;
    return -1;
  }
  for (; !nilp(p); p = cdr(p)) {
    e = car(p);
    if (e->type == nt_symbol) {
      s = sym_name(e);
    } else if (e->type == nt_integer) {
      s = int_to_text(e->value.integer, num);
    } else {
      _eval_error = et_type;
      return -1;
    }
    n = (int)strlen(s);
    if (len + n >= IMPLODE_MAX) {
      _eval_error = et_range;
      return -1;
    }
    memcpy(atom_text + len, s, n);
    len += n;
  }
  atom_text[len] = '\0';
  return len;
}

/* (implode-symbol LIST) => the symbol whose name is the concatenation of
   the elements' names, even if it looks like a number: the result of
   (implode-symbol '(9 9 9 9 9)) is the symbol |99999|. An empty list gives
   the empty-named symbol ||. */
node_t *builtin_implode_symbol(node_t *args) {
  if (implode_text(args) < 0)
    return NULL;
  return make_symbol_node(atom_text);
}

/* (implode LIST) => like implode-symbol, but a result that looks like a
   decimal integer ("12", "-7") is returned as that integer, and an empty
   list gives nil. A number outside -32768..32767 is a range error; use
   implode-symbol to get it as a symbol instead. */
node_t *builtin_implode(node_t *args) {
  node_t *p;
  int len, n, i;
  char neg;
  parser_state_t saved;
  if ((len = implode_text(args)) < 0)
    return NULL;
  if (len == 0)
    return nil;
  neg = (atom_text[0] == '-');
  i = neg ? 1 : 0;
  if (i < len) {
    for (n = i; n < len; ++n)
      if (atom_text[n] < '0' || atom_text[n] > '9')
        break;
    if (n == len) {                      /* all digits: an integer */
      /* Parse it with the reader, so the range rules are the same as for
         typed numbers. Implode can run in the middle of the REPL's or
         load's parse, so save and restore the parser around it. */
      parser_save(&saved);
      init_parser(atom_text);
      p = read_integer(10);
      parser_restore(&saved);
      if (!p)
        _eval_error = et_range;
      return p;
    }
  }
  return make_symbol_node(atom_text);
}

node_t *builtin_banner(node_t *args) {
  builtin_color(cons(make_integer_node(1), cons(make_integer_node(0), nil)));
  chrout(147);
  putln("\nWelcome to Commander X6-Scheme " X6_VERSION ".");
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
  unsigned int total;
  if (!check_args(args, ""))   /* no arguments */
    return NULL;
  /* At most 8 KB of node heap plus a few KB of C heap and 1 KB of arena,
     so the total fits in 15 bits; clamp just in case. */
  total = (unsigned int)blocks_available() * sizeof(block_t)
          + _heapmaxavail() + sym_arena_avail();
  return make_integer_node(total > (unsigned int)INTEGER_MAX
                           ? INTEGER_MAX : (integer_t)total);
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

/*
 * 16-bit integer arithmetic with overflow detection. Each helper computes
 * *r and returns 1, or returns 0 (and sets et_range) if the true result
 * doesn't fit in integer_t. Only 16-bit operations are used, so none of
 * cc65's 32-bit runtime is linked. (When floats are added, these are where
 * an overflowing result gets promoted instead.)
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

node_t *builtin_abs(node_t *args) {
  integer_t n;
  if (!check_args(args, "i"))   /* one integer */
    return NULL;
  n = car(args)->value.integer;
  if (n < 0 && !int_sub(0, n, &n))
    return NULL;
  return make_integer_node(n);
}

node_t *builtin_add(node_t *args) {
  node_t *result;
  node_t *p;
  if (!check_args(args, "*i"))
    return NULL;
  result = make_integer_node(0);
  for (p = args; !nilp(p); p = cdr(p))
    if (!int_add(result->value.integer, car(p)->value.integer,
                 &result->value.integer))
      return NULL;
  return result;
}

node_t *builtin_mul(node_t *args) {
  node_t *result, *p;
  if (!check_args(args, "*i"))   /* zero or more integers */
    return NULL;
  result = make_integer_node(1);
  for (p = args; !nilp(p); p = cdr(p))
    if (!int_mul(result->value.integer, car(p)->value.integer,
                 &result->value.integer))
      return NULL;
  return result;
}

/* Shared left fold for - and /: (op a) applies to (identity, a), and
   (op a b c ...) folds left from a. */
static node_t *fold_left(node_t *args, integer_t identity,
                         char (*op)(integer_t, integer_t, integer_t *)) {
  node_t *result, *p;
  if (!check_args(args, "i*i"))   /* one or more integers */
    return NULL;
  if (nilp(cdr(args))) {
    result = make_integer_node(identity);
    p = args;
  } else {
    result = make_integer_node(car(args)->value.integer);
    p = cdr(args);
  }
  for (; !nilp(p); p = cdr(p))
    if (!op(result->value.integer, car(p)->value.integer,
            &result->value.integer))
      return NULL;
  return result;
}

node_t *builtin_sub(node_t *args) { return fold_left(args, 0, int_sub); }
node_t *builtin_div(node_t *args) { return fold_left(args, 1, int_div); }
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


/* (lsb n), (msb n): the low and high bytes of n as a 16-bit word. */
node_t *builtin_lsb(node_t *args) {
  if (!check_args(args, "i"))   /* one integer */
    return NULL;
  return make_integer_node((uint16_t)car(args)->value.integer & 0xff);
}

node_t *builtin_msb(node_t *args) {
  if (!check_args(args, "i"))   /* one integer */
    return NULL;
  return make_integer_node((uint16_t)car(args)->value.integer >> 8);
}

/*
 * Memory access. Addresses are 16-bit integers treated as unsigned, so
 * $9FB5 (which reads as -24651) and -1 ($FFFF) both work. Byte values may
 * be -128..255; word values are any integer. poke and pokew return the
 * old contents. peekw of a value >= $8000 returns it as a negative number.
 */
#define ADDR(node) ((uint16_t)(node)->value.integer)

/* The byte value of an integer argument (-128..255), or -1 after setting
   et_range. */
static int byte_value(node_t *node) {
  integer_t v = node->value.integer;
  if (v < -128 || v > 255) {
    _eval_error = et_range;
    return -1;
  }
  return (uint8_t)v;
}

node_t *builtin_peek(node_t *args) {
  if (!check_args(args, "i"))   /* one integer (address) */
    return NULL;
  return make_integer_node(*(uint8_t *)ADDR(car(args)));
}

node_t *builtin_peekw(node_t *args) {
  if (!check_args(args, "i"))   /* one integer (address) */
    return NULL;
  return make_integer_node((integer_t)*(uint16_t *)ADDR(car(args)));
}

node_t *builtin_poke(node_t *args) {
  uint8_t *addr;
  uint8_t old;
  int v;
  if (!check_args(args, "ii"))   /* address, value */
    return NULL;
  if ((v = byte_value(cadr(args))) < 0)
    return NULL;
  addr = (uint8_t *)ADDR(car(args));
  old = *addr;
  *addr = (uint8_t)v;
  return make_integer_node(old);
}

node_t *builtin_pokew(node_t *args) {
  uint16_t *addr;
  uint16_t old;
  if (!check_args(args, "ii"))   /* address, value */
    return NULL;
  addr = (uint16_t *)ADDR(car(args));
  old = *addr;
  *addr = (uint16_t)cadr(args)->value.integer;
  return make_integer_node((integer_t)old);
}

#if defined(__CX16__)
/*
 * (vpeek addr [bank]), (vpoke addr value [bank]): VERA video memory. VRAM
 * is 17 bits; addr is the low 16 bits and bank (0 or 1, default 0) is bit
 * 16. Sets VERA data port 0's address directly, which avoids cc65's
 * 32-bit vpeek()/vpoke() interface.
 */
/* The optional bank argument (0 or 1), or et_range. */
static char vera_bank(node_t *args) {
  integer_t bank = 0;
  if (!nilp(args)) {
    bank = car(args)->value.integer;
    if (bank & ~1) {
      _eval_error = et_range;
      return 0;
    }
  }
  return (char)bank;
}

static void vera_select(uint16_t addr, char bank) {
  VERA.control &= ~1;                 /* ADDRSEL = 0: use data port 0 */
  VERA.address = addr;
  VERA.address_hi = bank;             /* bit 16; no auto-increment */
}

node_t *builtin_vpeek(node_t *args) {
  char bank;
  if (!check_args(args, "i?i"))   /* address, optional bank */
    return NULL;
  bank = vera_bank(cdr(args));
  if (_eval_error)
    return NULL;
  vera_select(ADDR(car(args)), bank);
  return make_integer_node(VERA.data0);
}

node_t *builtin_vpoke(node_t *args) {
  char bank;
  uint8_t old;
  int v;
  if (!check_args(args, "ii?i"))   /* address, value, optional bank */
    return NULL;
  if ((v = byte_value(cadr(args))) < 0)
    return NULL;
  bank = vera_bank(cddr(args));
  if (_eval_error)
    return NULL;
  vera_select(ADDR(car(args)), bank);
  old = VERA.data0;                   /* increment is 0: address stays put */
  VERA.data0 = (uint8_t)v;
  return make_integer_node(old);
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
/* Build the list (*a *b *c *d) of byte values, back to front, rooting the
   partial list and each new integer across the allocations. */
static node_t *byte_list(unsigned char *a, unsigned char *b, unsigned char *c,
                         unsigned char *d) {
  unsigned char *vals[4];
  signed char i;
  node_t *list = nil, *num;
  vals[0] = a; vals[1] = b; vals[2] = c; vals[3] = d;
  for (i = 3; i >= 0; --i) {
    gc_push_root(list);
    num = make_integer_node(*vals[i]);
    gc_push_root(num);
    list = cons(num, list);
    gc_pop_root();
    gc_pop_root();
  }
  return list;
}

node_t *builtin_sys(node_t *args) {
  node_t *p;
  struct regs r;

  /* At least the address; up to 4 more register/flag bytes.
     All must be integers. The per-byte range is checked by get_byte. */
  if (!check_args(args, "i*i"))
    return NULL;
  p = car(args);

  /* Clean defaults each call: flags = 0 => interrupts on, decimal off. */
  r.a = 0;
  r.x = 0;
  r.y = 0;
  r.flags = 0;
  r.pc = ADDR(p);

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

  return byte_list(&r.a, &r.x, &r.y, &r.flags);
}

/* ------------------------------------------------------------------ */
/* Register access + graphics, moved out of the prelude to save heap.  */
/*                                                                      */
/* The X16 KERNAL graphics routines read 16-bit parameters from zero-  */
/* page words at addresses 2, 4, 6, ... ("register" N lives at 2+2*N). */
/* These builtins pour a Scheme list into those words and then call    */
/* the KERNAL routine via _sys — the same thing the old prelude        */
/* (r/args!/arg!/call/callsys/frame/...) did, but in C with no node    */
/* heap cost and no per-element arg! recursion.                         */
/* ------------------------------------------------------------------ */

/* zero-page word "register" N. */
static uint16_t *reg_ptr(integer_t n) {
  return (uint16_t *)(uint16_t)(2 + 2 * n);
}

/* (r N) -> address of register N (2 + 2N). */
node_t *builtin_r(node_t *args) {
  if (!check_args(args, "i"))
    return NULL;
  return make_integer_node(2 + 2 * car(args)->value.integer);
}

/* (r@ N) -> word value of register N. */
node_t *builtin_r_get(node_t *args) {
  if (!check_args(args, "i"))
    return NULL;
  return make_integer_node((integer_t)*reg_ptr(car(args)->value.integer));
}

/* (r! N V) -> store word V into register N; returns V. */
node_t *builtin_r_set(node_t *args) {
  integer_t v;
  if (!check_args(args, "ii"))
    return NULL;
  v = cadr(args)->value.integer;
  *reg_ptr(car(args)->value.integer) = (uint16_t)v;
  return cadr(args);
}

/* Write each element of 'vals' (a list of integers) into zero-page
   registers 0,1,2,... Returns et_ok, or sets _eval_error and returns
   et_type on a non-integer element. */
static error_t poke_args(node_t *vals) {
  integer_t n = 0;
  while (!nilp(vals)) {
    if (car(vals)->type != nt_integer) {
      _eval_error = et_type;
      return et_type;
    }
    *reg_ptr(n++) = (uint16_t)car(vals)->value.integer;
    vals = cdr(vals);
  }
  return et_ok;
}

/* Invoke a KERNAL routine at 'addr' with A/X/Y all 0 and the given flags
   byte (bit 0 = carry). Several X16 GRAPH routines use carry as a mode
   flag (e.g. fill vs outline), matching the old prelude which passed the
   fill flag as the sys "preg" (processor status) argument. */
static void sys_call_f(uint16_t addr, uint8_t flags) {
  struct regs rr;
  rr.a = 0; rr.x = 0; rr.y = 0; rr.flags = flags;
  rr.pc = addr;
  _sys(&rr);
}

/* Invoke a KERNAL routine with A/X/Y/flags all 0. */
static void sys_call(uint16_t addr) {
  sys_call_f(addr, 0);
}

/* (call ADDR ARGLIST): poke ARGLIST into registers, then call ADDR. */
node_t *builtin_lcall(node_t *args) {
  if (!check_args(args, "i?p"))
    return NULL;
  if (poke_args(cadr(args)))
    return NULL;
  sys_call(ADDR(car(args)));
  return nil;
}

/* (callsys ADDR ARGLIST A X Y P): poke ARGLIST, then call ADDR with the
   given A/X/Y/flags register values. */
node_t *builtin_lcallsys(node_t *args) {
  struct regs rr;
  if (!check_args(args, "i?piiii"))
    return NULL;
  if (poke_args(cadr(args)))
    return NULL;
  rr.pc    = ADDR(car(args));
  rr.a     = (uint8_t)caddr(args)->value.integer;
  rr.x     = (uint8_t)car(cdr(cddr(args)))->value.integer;       /* 4th */
  rr.y     = (uint8_t)car(cddr(cddr(args)))->value.integer;      /* 5th */
  rr.flags = (uint8_t)car(cdr(cddr(cddr(args))))->value.integer; /* 6th */
  _sys(&rr);
  return nil;
}

#ifdef __CX16__
/* (screen MODE): KERNAL screen_mode at $ff5f with A = MODE. */
node_t *builtin_screen(node_t *args) {
  struct regs rr;
  if (!check_args(args, "i"))
    return NULL;
  rr.a = (uint8_t)car(args)->value.integer;
  rr.x = 0; rr.y = 0; rr.flags = 0; rr.pc = 0xff5f;
  _sys(&rr);
  return nil;
}

/* (gr): switch to 320x200 graphics (screen 128) then clear via $ff20. */
node_t *builtin_gr(node_t *args) {
  struct regs rr;
  if (!check_args(args, ""))
    return NULL;
  /* screen 128 */
  rr.a = 128; rr.x = 0; rr.y = 0; rr.flags = 0; rr.pc = 0xff5f;
  _sys(&rr);
  /* GRAPH_clear ($ff20) with reg 0 = 0 */
  *reg_ptr(0) = 0;
  sys_call(0xff20);
  return nil;
}

/*
 * Shared rectangle-based primitive. The KERNAL routine at 'addr' reads
 * x,y,width,height from registers 0..3. 'colr' sets the draw color via
 * GRAPH_set_colors ($ff29): outline uses stroke only; filled sets both
 * stroke and fill. 'fill' selects outline (0) vs filled (1).
 */
static node_t *draw_rect_prim(node_t *args, uint16_t addr, char fill) {
  struct regs rr;
  integer_t x, y, w, h, colr;
  if (!check_args(args, "iiiii"))   /* x y width height color */
    return NULL;
  x = car(args)->value.integer;
  y = cadr(args)->value.integer;
  w = caddr(args)->value.integer;
  h = car(cdr(cddr(args)))->value.integer;
  colr = car(cddr(cddr(args)))->value.integer;

  /* Set the draw color(s) via GRAPH_set_colors ($ff29). The old prelude
     did (sys $ff29 color) for outline and (sys $ff29 color color) for
     filled — i.e. A = stroke color always, and for filled shapes X = the
     same color too. */
  rr.a = (uint8_t)colr;
  rr.x = fill ? (uint8_t)colr : 0;
  rr.y = 0; rr.flags = 0; rr.pc = 0xff29;
  _sys(&rr);

  *reg_ptr(0) = (uint16_t)x;
  *reg_ptr(1) = (uint16_t)y;
  *reg_ptr(2) = (uint16_t)w;
  *reg_ptr(3) = (uint16_t)h;
  /* Call the draw routine with carry = fill, exactly as the old prelude
     passed preg (processor status) = fill to callsys. */
  sys_call_f(addr, fill ? 0x01 : 0x00);
  return nil;
}

node_t *builtin_frame(node_t *args) { return draw_rect_prim(args, 0xff2f, 0); }
node_t *builtin_rect (node_t *args) { return draw_rect_prim(args, 0xff2f, 1); }
node_t *builtin_ring (node_t *args) { return draw_rect_prim(args, 0xff35, 0); }
node_t *builtin_oval (node_t *args) { return draw_rect_prim(args, 0xff35, 1); }

/* (line X1 Y1 X2 Y2 COLOR): set stroke color, poke 4 coords, draw. */
node_t *builtin_line(node_t *args) {
  struct regs rr;
  if (!check_args(args, "iiiii"))
    return NULL;
  rr.a = (uint8_t)car(cddr(cddr(args)))->value.integer;  /* color (5th) */
  rr.x = 0; rr.y = 0; rr.flags = 0; rr.pc = 0xff29;
  _sys(&rr);
  *reg_ptr(0) = (uint16_t)car(args)->value.integer;
  *reg_ptr(1) = (uint16_t)cadr(args)->value.integer;
  *reg_ptr(2) = (uint16_t)caddr(args)->value.integer;
  *reg_ptr(3) = (uint16_t)car(cdr(cddr(args)))->value.integer;
  sys_call(0xff2c);
  return nil;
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

/*
 * (eq? a b), also registered as eqv?. Values with identity (pairs,
 * closures, macros) are the same only if they're the same object. So are
 * symbols, nil and the unspecified value, which each have exactly one node
 * (a symbol's node is embedded in its symbol_t). Integers and builtins
 * compare by value, because they're boxed in fresh nodes: every integer
 * is a new node, and a builtin used as a value gets a new node each time.
 * Floats will need
 * eqv? to also require the same type: (eqv? 2 2.0) is false.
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
  default:         same = 0;                     /* distinct objects */
  }
  return same ? true : nil;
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
  integer_t prev = 0, cur;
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

/* (jiffies): the 60 Hz clock (KERNAL RDTIM), as its low 15 bits, 0..32767.
   It wraps about every 9 minutes; the difference of two readings is always
   in range, and is negative if the clock wrapped in between (add 32768). */
static uint16_t jiffies;
node_t *builtin_jiffies(node_t *args) {
  if (!check_args(args, ""))   /* no arguments */
    return NULL;
  __asm__("jsr $ffde");          /* RDTIM: A = low, X = middle, Y = high */
  __asm__("sta %v", jiffies);
  __asm__("stx %v+1", jiffies);
  return make_integer_node((integer_t)(jiffies & 0x7FFF));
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

/* (arithmetic-shift n count): n * 2^count. A negative count shifts right,
   keeping the sign (so -1 >> anything is -1). A left shift that loses
   significant bits is a range error, like any other overflow. */
node_t *builtin_arithmetic_shift(node_t *args) {
  integer_t n, count, result;
  if (!check_args(args, "ii"))
    return NULL;
  n = car(args)->value.integer;
  count = cadr(args)->value.integer;
  if (count < 0) {
    result = count <= -15 ? (n < 0 ? -1 : 0) : n >> -count;
  } else if (n == 0) {
    result = 0;
  } else {
    if (count >= 15)
      return overflow(), (node_t *)0;
    result = (integer_t)((uint16_t)n << count);
    if ((result >> count) != n)       /* bits (or the sign) were lost */
      return overflow(), (node_t *)0;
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
 * in the interned symbol itself (sym_builtin), not as an environment
 * binding.  Adding a builtin = one line here + the function.  The table is
 * const, so it lives in program/ROM space, not the scarce $A000 heap.
 */
typedef struct {
  const char *name;
  function_t  fn;
} builtin_reg_t;

node_t *builtin_load(node_t *args);   /* load.c */

static const builtin_reg_t builtin_table[] = {
  { "+", builtin_add },
  { "-", builtin_sub },
  { "*", builtin_mul },
  { "/", builtin_div },
  { "remainder", builtin_remainder },
  { "modulo", builtin_modulo },
  { "quotient", builtin_quotient },
  { "<", builtin_lt },
  { "<=", builtin_le },
  { "=", builtin_eq },
  { "eq?", builtin_eqp },
  { "eqv?", builtin_eqp },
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
  { "call", builtin_lcall },
  { "callsys", builtin_lcallsys },
  { "car", builtin_car },
  { "cdr", builtin_cdr },
  { "char->integer", builtin_asc },
  { "clear", builtin_clear },
  { "color", builtin_color },
  { "cons", builtin_cons },
  { "write-char", builtin_chrout },
  { "display", builtin_display },
  { "newline", builtin_newline },
  { "void", builtin_void },
  { "load", builtin_load },
  { "version", builtin_version },
  { "explode", builtin_explode },
  { "gensym", builtin_gensym },
  { "implode", builtin_implode },
  { "implode-symbol", builtin_implode_symbol },
  { "exit", builtin_exit },
  { "free", builtin_free },
  { "integer->char", builtin_chr },
  { "jiffies", builtin_jiffies },
  { "length", builtin_length },
  { "list", builtin_list },
  { "lsb", builtin_lsb },
  { "msb", builtin_msb },
  { "nil?", builtin_nilp },
  { "peek", builtin_peek },
  { "peekw", builtin_peekw },
  { "poke", builtin_poke },
  { "pokew", builtin_pokew },
  { "r", builtin_r },
  { "r@", builtin_r_get },
  { "r!", builtin_r_set },
  { "sys", builtin_sys },
#if defined(__CX16__)
  { "frame", builtin_frame },
  { "gr", builtin_gr },
  { "line", builtin_line },
  { "oval", builtin_oval },
  { "rect", builtin_rect },
  { "ring", builtin_ring },
  { "screen", builtin_screen },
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
  true = make_symbol_node("#t"); gc_push_root(true);  /* root across the next allocation */
  make_binding(env, make_symbol_node("true"), true); gc_pop_root();
  /* #t is how true prints, so it must read back: bind it to itself (true
     is already reachable via the "true" binding, so no root needed). */
  make_binding(env, true, true);
  make_binding(env, make_symbol_node("#f"), nil);
  make_binding(env, make_symbol_node("false"), nil);

  /* Functions are registered on their symbols — zero heap nodes. */
  for (b = builtin_table; b->name; ++b)
    intern_builtin(b->name, b->fn);
}
