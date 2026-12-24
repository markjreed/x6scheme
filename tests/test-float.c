/* Host test for floats: reading literals and printing them (phase 2).
   Uses the C-double stand-in for the ROM math library in fp.c, which
   formats text with the ROM's FOUT rules. */
#include "environment.h"
#include "eval.h"
#include "fp.h"
#include "heap.h"
#include "lists.h"
#include "numbers.h"
#include "read.h"
#include "symbol.h"
#include "types.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void chrout(unsigned char ch) { putchar(ch); }
void putstr(char *s) { fputs(s, stdout); }
void putln(char *s) { fputs(s, stdout); putchar('\n'); }
void putint(int v) { printf("%d", v); }
void debug_printf(char *fmt, ...) { (void)fmt; }
void debug_putc(char ch) { (void)ch; }
void debug_puts(char *s) { (void)s; }
void dump_ast(node_t *n, char l) { (void)n; (void)l; }
void panic(char *m) { fprintf(stderr, "PANIC: %s\n", m); exit(2); }
node_t *true;
static node_t *b_list(node_t *a) { return a; }
static node_t *b_car(node_t *a) { return car(car(a)); }
void load_builtins(node_t *env) {
  make_binding(env, make_symbol_node("nil"), nil);
  true = make_symbol_node("#t"); gc_push_root(true);
  make_binding(env, make_symbol_node("true"), true); gc_pop_root();
  intern_builtin("list", b_list);
  intern_builtin("car", b_car);
  /* the real arithmetic builtins (numbers.c) */
  intern_builtin("+", builtin_add);
  intern_builtin("-", builtin_sub);
  intern_builtin("*", builtin_mul);
  intern_builtin("/", builtin_div);
  intern_builtin("<", builtin_lt);
  intern_builtin("<=", builtin_le);
  intern_builtin("=", builtin_eq);
  intern_builtin(">=", builtin_ge);
  intern_builtin(">", builtin_gt);
  intern_builtin("eqv?", builtin_eqp);
  intern_builtin("quotient", builtin_quotient);
  intern_builtin("remainder", builtin_remainder);
  intern_builtin("abs", builtin_abs);
  intern_builtin("number?", builtin_numberp);
  intern_builtin("integer?", builtin_integerp);
  intern_builtin("exact?", builtin_exactp);
  intern_builtin("inexact?", builtin_inexactp);
  intern_builtin("exact", builtin_exact);
  intern_builtin("floor", builtin_floor);
  intern_builtin("fp-func", builtin_fp_func);
}
static int failures = 0;
static node_t *g_env;
static error_t last_error;
static node_t *run(const char *src) {
  node_t *expr, *result = nil;
  gc(g_env);
  init_parser((char *)src);
  last_error = et_ok;
  while ((expr = read_node())) {
    gc_push_root(expr); result = eval(expr, g_env); gc_pop_root();
    if (!result) { last_error = eval_error(); return NULL; }
  }
  if (parse_error() != et_ok) { last_error = parse_error(); return NULL; }
  return result;
}
/* the printed form of src's value, or "error N" */
static const char *show(const char *src) {
  static char buf[256];
  node_t *r = run(src);
  FILE *f, *save;
  if (!r) { snprintf(buf, sizeof buf, "error %d", (int)last_error); return buf; }
  f = fmemopen(buf, sizeof buf, "w");
  save = stdout; stdout = f; print_node(r); fflush(f); stdout = save;
  fclose(f);
  buf[strcspn(buf, "\n")] = 0;
  return buf;
}
static void expect(const char *src, const char *want) {
  const char *got = show(src);
  if (strcmp(got, want)) { printf("FAIL %-28s -> %s (expected %s)\n", src, got, want); failures++; }
  else printf("ok   %-28s = %s\n", src, got);
}
static void expect_type(const char *src, node_type_t t) {
  node_t *r = run(src);
  if (!r || r->type != t) { printf("FAIL %-28s -> type %d (expected %d)\n", src, r ? r->type : -1, t); failures++; }
  else printf("ok   %-28s : type %d\n", src, t);
}
int main(void) {
  char src[64];
  int i;
  g_env = make_env(nil); gc_set_base(g_env);
  load_builtins(g_env);
  eval_init();
  /* literals that read as floats, printed in FOUT's format */
  expect("1.5", "1.5");
  expect(".5", ".5");
  expect("-.5", "-.5");
  expect("-2.25", "-2.25");
  expect("0.1", ".1");
  expect("1.", "1");
  expect("3.0", "3");
  expect("1e3", "1000");
  expect("1E3", "1000");
  expect("2.5e+2", "250");
  expect("1.5e-3", "1.5E-03");
  expect("0.01", ".01");
  expect("0.001", "1E-03");
  expect("1e8", "100000000");
  expect("1e9", "1E+09");
  expect("1234567890", "1.23456789E+09");
  expect("123456789", "123456789");
  expect("0.0", "0");
  expect("1e38", "1E+38");
  /* integers stay integers; too big ones become floats */
  expect_type("32767", nt_integer);
  expect_type("-32768", nt_integer);
  expect_type("32768", nt_float);
  expect_type("-32769", nt_float);
  expect("40000", "40000");
  expect("-40000", "-40000");
  /* errors: too big for a float, exponent past 99, malformed */
  expect("1e40", "error 5");
  expect("1e100", "error 5");
  expect("1.5x", "error 1");
  expect("1.2.3", "error 1");
  expect("1e", "error 1");
  expect("12abc", "error 1");
  /* in data, and surviving garbage collection */
  expect("'(1.5 2 -3.25)", "(1.5 2 -3.25)");
  expect("(car '(2.75 1))", "2.75");
  run("(define keep (list 1.5 2.5 3.5))");
  for (i = 0; i < 40; i++) {           /* churn: lots of short-lived floats */
    snprintf(src, sizeof src, "(list %d.25 %d.5 %d.75)", i, i, i);
    run(src);
  }
  expect("keep", "(1.5 2.5 3.5)");
  /* arithmetic: integers stay integers, any float makes a float */
  expect("(+ 1 2)", "3");
  expect_type("(+ 1 2)", nt_integer);
  expect("(+ 1.5 2)", "3.5");
  expect("(+ 1 2.5 3)", "6.5");
  expect("(- 5.5)", "-5.5");
  expect("(- 10 2.5)", "7.5");
  expect("(- 1 0.25 0.25)", ".5");
  expect("(* 2 2.5)", "5");
  expect_type("(* 2 2.5)", nt_float);
  expect("(+)", "0");
  expect("(*)", "1");
  expect("(- 0.1 0.1)", "0");
  /* division: exact stays an integer, otherwise a float */
  expect("(/ 6 2)", "3");
  expect_type("(/ 6 2)", nt_integer);
  expect("(/ 7 2)", "3.5");
  expect_type("(/ 7 2)", nt_float);
  expect("(/ -7 2)", "-3.5");
  expect("(/ 1 3)", ".333333333");
  expect("(/ 2)", ".5");
  expect("(/ 1)", "1");
  expect("(/ 12 2 3)", "2");
  expect("(/ 12 5 2)", "1.2");
  expect("(/ 1.5 .5)", "3");
  /* errors: division by zero, float overflow */
  expect("(/ 1 0)", "error 5");
  expect("(/ 1.5 0)", "error 5");
  expect("(* 1e30 1e30)", "error 5");
  /* integer overflow redoes the whole operation in floats */
  expect("(+ 32767 1)", "32768");
  expect_type("(+ 32767 1)", nt_float);
  expect("(* 300 300)", "90000");
  expect("(- -32768 1)", "-32769");
  expect("(/ -32768 -1)", "32768");
  expect("(+ 32767 1 -1)", "32767");
  expect_type("(+ 32767 1 -1)", nt_float);  /* a float, though it fits */
  expect("(+ 1 'a)", "error 3");
  expect("(quotient 7.5 2)", "error 3");     /* not a whole number */
  /* integer-only builtins accept whole floats that fit in 16 bits */
  expect("(quotient 10.0 4)", "2");
  expect_type("(quotient 10.0 4)", nt_integer);
  expect("(remainder (+ 32767 1 -1) 10)", "7");
  expect("(quotient -32768.0 2)", "-16384");
  expect("(quotient 32768.0 2)", "error 5");  /* doesn't fit: range */
  expect("(remainder (* 300 300) 7)", "error 5");
  /* abs: integers stay integers, floats floats; -32768 becomes a float */
  expect("(abs -7)", "7");
  expect_type("(abs -7)", nt_integer);
  expect("(abs -2.5)", "2.5");
  expect("(abs -5.0)", "5");
  expect_type("(abs -5.0)", nt_float);
  expect("(abs -32768)", "32768");
  expect_type("(abs -32768)", nt_float);
  expect("(abs 'x)", "error 3");
  /* comparisons across integers and floats */
  expect("(< 1 1.5 2)", "#t");
  expect("(< 1 2.5 2)", "nil");
  expect("(= 2 2.0)", "#t");
  expect("(= 0.1 0.1)", "#t");
  expect("(>= 3.0 3 2.9)", "#t");
  expect("(> 1e10 32767)", "#t");
  expect("(<= -1.5 -1.5 0)", "#t");
  expect("(< 2 1)", "nil");
  /* eqv?: floats by value, never equal to an integer */
  expect("(eqv? 1.5 1.5)", "#t");
  expect("(eqv? 2.0 2.0)", "#t");
  expect("(eqv? 2 2.0)", "nil");
  expect("(eqv? 1.5 2.5)", "nil");
  /* fp_from_u24 (current-jiffy past 15 bits): exact 24-bit values */
  {
    static const struct { unsigned char h, m, l; const char *want; } u[] = {
      {0, 0, 0, "0"}, {0, 0, 1, "1"}, {0, 0x80, 0, "32768"},
      {0, 0xFF, 0xFF, "65535"}, {0x12, 0x34, 0x56, "1193046"},
      {0x4F, 0x1A, 0x00, "5184000"}, {0xFF, 0xFF, 0xFF, "16777215"},
    };
    int k;
    for (k = 0; k < (int)(sizeof u / sizeof u[0]); k++) {
      fp_from_u24(u[k].h, u[k].m, u[k].l);
      if (strcmp(fp_text(), u[k].want)) {
        printf("FAIL fp_from_u24 %s -> %s\n", u[k].want, fp_text());
        failures++;
      } else {
        printf("ok   fp_from_u24 %s\n", u[k].want);
      }
    }
  }
  /* phase 4: predicates */
  expect("(list (number? 1) (number? 1.5) (number? 'a) (number? nil))", "(#t #t nil nil)");
  expect("(list (integer? 3) (integer? 3.0) (integer? 3.5) (integer? 'a))", "(#t #t nil nil)");
  expect("(list (integer? 1e20) (integer? -2.0) (integer? 0.1))", "(#t #t nil)");
  expect("(list (exact? 3) (exact? 3.5) (inexact? 3) (inexact? 3.5))", "(#t nil nil #t)");
  expect("(exact? 'a)", "error 3");
  expect("(number?)", "error 2");
  /* exact: a whole float becomes an integer */
  expect("(list (exact 3) (exact 3.0) (exact -7.0))", "(3 3 -7)");
  expect_type("(exact 3.0)", nt_integer);
  expect("(exact 3.5)", "error 3");
  expect("(exact 40000.0)", "error 5");
  expect("(exact 1e20)", "error 5");
  /* floor: integers unchanged, floats stay floats */
  expect("(list (floor 2.5) (floor -2.5) (floor 3) (floor -0.5) (floor 2.0))", "(2 -3 3 -1 2)");
  expect_type("(floor 2.5)", nt_float);
  expect_type("(floor 7)", nt_integer);
  expect("(+ 1 (floor 2.5))", "3");
  expect("(floor 'a)", "error 3");
  /* fp-func: the ROM functions by number; always a float */
  expect("(fp-func 0 -2.5)", "-3");
  expect("(fp-func 1 2.25)", "1.5");
  expect("(fp-func 1 16)", "4");
  expect_type("(fp-func 1 16)", nt_float);
  expect("(fp-func 1 -4)", "error 5");
  expect("(fp-func 2 100)", "error 5");
  expect("(fp-func 3 0)", "error 5");
  expect("(fp-func 8 1)", "error 5");
  expect("(fp-func -1 1)", "error 5");
  expect("(fp-func 5 0)", "1");
  expect("(fp-func 4 0)", "0");
  expect("(fp-func 7 0)", "0");
  expect("(fp-func 1)", "error 2");
  expect("(fp-func 1 'a)", "error 3");
  printf("\n%s (%d failure%s)\n", failures ? "FAILURES" : "ALL PASS",
         failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
