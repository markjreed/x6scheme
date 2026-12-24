/* Host test for math.scm: rounding and the math functions, run with the real
   prelude and the real number builtins (numbers.c), on the C-double stand-in
   for the ROM math library. math.scm is read from the repository root. */
#include "environment.h"
#include "eval.h"
#include "fp.h"
#include "heap.h"
#include "lists.h"
#include "numbers.h"
#include "prelude.h"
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
void load_builtins(node_t *env);   /* tests/host-builtins.c */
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
static void load_file(const char *name) {
  static char buf[8192];
  FILE *f = fopen(name, "r");
  size_t n;
  if (!f) { printf("FATAL: can't open %s\n", name); exit(2); }
  n = fread(buf, 1, sizeof buf - 1, f);
  fclose(f);
  buf[n] = 0;
  if (!run(buf)) { printf("FATAL: loading %s failed (error %d)\n", name, (int)last_error); exit(2); }
}
/* |got - want| < 1e-6, as the ROM and the host's doubles differ in the last
   digit or two */
static void near(const char *src, const char *want) {
  char buf[200];
  snprintf(buf, sizeof buf, "(< (abs (- %s %s)) 0.000001)", src, want);
  expect(buf, "#t");
}
int main(void) {
  g_env = make_env(nil); gc_set_base(g_env);
  load_builtins(g_env);
  /* the real numbers replace the host test's integer-only ones */
  intern_builtin("+", builtin_add);
  intern_builtin("-", builtin_sub);
  intern_builtin("*", builtin_mul);
  intern_builtin("/", builtin_div);
  intern_builtin("<", builtin_lt);
  intern_builtin("=", builtin_eq);
  intern_builtin(">", builtin_gt);
  intern_builtin("abs", builtin_abs);
  intern_builtin("number?", builtin_numberp);
  intern_builtin("integer?", builtin_integerp);
  intern_builtin("exact?", builtin_exactp);
  intern_builtin("inexact?", builtin_inexactp);
  intern_builtin("exact", builtin_exact);
  intern_builtin("floor", builtin_floor);
  intern_builtin("fp-func", builtin_fp_func);
  eval_init();
  if (run_prelude(g_env) != et_ok) { printf("FATAL: prelude failed\n"); return 1; }
  load_file("math.scm");
  gc_seal_request();                       /* as the REPL does after a load */
  gc(g_env);
  /* ceiling, truncate */
  expect("(list (ceiling 2.5) (ceiling -2.5) (ceiling 3) (ceiling -0.5))", "(3 -2 3 0)");
  expect("(list (truncate 2.5) (truncate -2.5) (truncate 3) (truncate -0.5))", "(2 -2 3 0)");
  expect_type("(ceiling 3)", nt_integer);
  expect_type("(truncate 3)", nt_integer);
  expect_type("(ceiling 2.5)", nt_float);
  expect("(ceiling 'a)", "error 3");
  /* round: halves to even; integers unchanged */
  expect("(list (round 2.5) (round 3.5) (round -2.5) (round -3.5))", "(2 4 -2 -4)");
  expect("(list (round 0.5) (round 1.5) (round -0.5) (round -1.5))", "(0 2 0 -2)");
  expect("(list (round 2.4) (round 2.6) (round -2.4) (round -2.6))", "(2 3 -2 -3)");
  expect("(list (round 100000.5) (round 100001.5) (round 99999.5))", "(100000 100002 100000)");
  expect("(round 12345.678)", "12346");
  expect_type("(round 7)", nt_integer);
  expect_type("(round 2.5)", nt_float);
  expect("(round 'a)", "error 3");
  /* inexact */
  expect_type("(inexact 3)", nt_float);
  expect_type("(inexact 3.5)", nt_float);
  expect("(inexact -32768)", "-32768");
  expect("(inexact 'a)", "error 3");
  /* sqrt: exact for exact squares */
  expect("(list (sqrt 16) (sqrt 0) (sqrt 1) (sqrt 32761))", "(4 0 1 181)");
  expect_type("(sqrt 16)", nt_integer);
  expect_type("(sqrt 2)", nt_float);
  expect_type("(sqrt 16.0)", nt_float);
  expect("(sqrt 2)", "1.41421356");
  expect("(sqrt 2.25)", "1.5");
  expect("(sqrt 1e10)", "100000");
  expect("(sqrt -4)", "error 5");
  expect("(sqrt)", "error 2");
  /* exp, log */
  near("(exp 1)", "2.718281828");
  expect("(exp 0)", "1");
  expect("(exp 100)", "error 5");
  near("(log 10)", "2.302585093");
  expect("(log 1)", "0");
  near("(log 8 2)", "3");
  near("(log 100 10)", "2");
  expect("(log 0)", "error 5");
  expect("(log -1)", "error 5");
  expect("(log 2 1)", "error 5");
  /* trigonometry */
  expect("(sin 0)", "0");
  near("(sin 1)", "0.841470985");
  expect("(cos 0)", "1");
  near("(cos 1)", "0.540302306");
  near("(tan 1)", "1.557407725");
  near("(* 4 (atan 1))", "3.141592654");
  expect("(atan 0)", "0");
  near("(atan 1 1)", "0.785398163");
  near("(atan 1 -1)", "2.35619449");
  near("(atan -1 -1)", "-2.35619449");
  near("(atan -1 1)", "-0.785398163");
  near("(atan 1 0)", "1.570796327");
  near("(atan -1 0)", "-1.570796327");
  near("(atan 0 -1)", "3.141592654");
  expect("(atan 0 1)", "0");
  expect("(atan 0 0)", "0");
  printf("\n%s (%d failure%s)\n", failures ? "FAILURES" : "ALL PASS",
         failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
