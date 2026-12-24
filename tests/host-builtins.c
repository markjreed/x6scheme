/*
 * Minimal host-side builtin set for the prelude test. Provides just the
 * primitives the prelude and test cases use (+ - * / = < > car cdr cons
 * null? list), registered the same zero-heap way as the real load_builtins.
 * Avoids pulling in the cx16/_sys/inline-asm parts of the real builtins.c.
 */
#include "argcheck.h"
#include "environment.h"
#include "eval.h"
#include "heap.h"
#include "lists.h"
#include "numbers.h"
#include "symbol.h"
#include "types.h"
#include <stddef.h>

node_t *true;

/* (Accumulate in locals: small integer nodes are shared, never changed.) */
static node_t *b_add(node_t *a) {
  node_t *p;
  integer_t r = 0;
  if (!check_args(a, "*i")) return NULL;
  for (p = a; !nilp(p); p = cdr(p)) r += car(p)->value.integer;
  return make_integer_node(r);
}
static node_t *b_sub(node_t *a) {
  node_t *p;
  integer_t r;
  if (!check_args(a, "i*i")) return NULL;
  if (nilp(cdr(a))) { r = 0; p = a; }
  else { r = car(a)->value.integer; p = cdr(a); }
  for (; !nilp(p); p = cdr(p)) r -= car(p)->value.integer;
  return make_integer_node(r);
}
static node_t *b_mul(node_t *a) {
  node_t *p;
  integer_t r = 1;
  if (!check_args(a, "*i")) return NULL;
  for (p = a; !nilp(p); p = cdr(p)) r *= car(p)->value.integer;
  return make_integer_node(r);
}
static node_t *b_car(node_t *a) {
  if (!check_args(a, "p")) return NULL;
  return nilp(car(a)) ? nil : caar(a);
}
static node_t *b_cdr(node_t *a) {
  if (!check_args(a, "p")) return NULL;
  return nilp(car(a)) ? nil : cdr(car(a));
}
static node_t *b_cons(node_t *a) {
  if (!check_args(a, "a?a")) return NULL;
  return nilp(cdr(a)) ? cons(car(a), nil) : cons(car(a), cadr(a));
}
static node_t *b_list(node_t *a) { return a; }
static node_t *b_nilp(node_t *a) {
  if (!check_args(a, "a")) return NULL;
  return nilp(car(a)) ? true : nil;
}
static node_t *b_length(node_t *a) {
  if (!check_args(a, "p")) return NULL;
  return make_integer_node(length(car(a)));
}
static node_t *cmp(node_t *a, char mode) {
  char first = 1; int prev = 0, cur; char ok;
  if (!check_args(a, "*i")) return NULL;
  for (; !nilp(a); a = cdr(a)) {
    cur = car(a)->value.integer;
    if (!first) {
      switch (mode) {
      case 0: ok = prev <  cur; break;
      case 1: ok = prev <= cur; break;
      case 2: ok = prev == cur; break;
      case 3: ok = prev >= cur; break;
      default: ok = prev >  cur; break;
      }
      if (!ok) return nil;
    }
    prev = cur; first = 0;
  }
  return true;
}
static node_t *b_lt(node_t *a) { return cmp(a, 0); }
static node_t *b_le(node_t *a) { return cmp(a, 1); }
static node_t *b_eq(node_t *a) { return cmp(a, 2); }
static node_t *b_gt(node_t *a) { return cmp(a, 4); }
/* host stub: just report a fixed "free" count so (free) is defined */
static node_t *b_eqp(node_t *a) { return car(a) == cadr(a) ? true : nil; }
static node_t *b_void(node_t *a) { (void)a; return unspecified; }
static node_t *b_symbolp(node_t *a) { return car(a)->type == nt_symbol ? true : nil; }
static node_t *b_pairp(node_t *a) { return car(a)->type == nt_pair ? true : nil; }
static node_t *b_gensym(node_t *a) { (void)a; return symbol_node(gensym()); }
static node_t *b_abs(node_t *a) { integer_t v = car(a)->value.integer; return make_integer_node(v < 0 ? -v : v); }
static node_t *b_free(node_t *a) { (void)a; return make_integer_node(13500); }

void load_builtins(node_t *env) {
  make_binding(env, make_symbol_node("nil"), nil);
  true = make_symbol_node("#t"); gc_push_root(true);  /* root across the next allocation */
  make_binding(env, make_symbol_node("true"), true); gc_pop_root();
  make_binding(env, true, true);   /* #t evaluates to itself, as in builtins.c */
  make_binding(env, true, true);   /* #t evaluates to itself, as in builtins.c */
  intern_builtin("+", b_add);
  intern_builtin("-", b_sub);
  intern_builtin("*", b_mul);
  intern_builtin("car", b_car);
  intern_builtin("cdr", b_cdr);
  intern_builtin("cons", b_cons);
  intern_builtin("list", b_list);
  intern_builtin("reverse", builtin_reverse);   /* the real ones (lists.c) */
  intern_builtin("append", builtin_append);
  intern_builtin("null?", b_nilp);
  intern_builtin("length", b_length);
  intern_builtin("<", b_lt);
  intern_builtin("<=", b_le);   /* take uses it */
  intern_builtin("=", b_eq);
  intern_builtin(">", b_gt);
  intern_builtin("free", b_free);
  intern_builtin("abs", b_abs);   /* a builtin in builtins.c too */
  intern_builtin("eq?", b_eqp);
  intern_builtin("eqv?", builtin_eqp);   /* the real one: numbers by value (equal? uses it) */
  intern_builtin("void", b_void);
  intern_builtin("symbol?", b_symbolp);
  intern_builtin("pair?", b_pairp);
  intern_builtin("gensym", b_gensym);
}
