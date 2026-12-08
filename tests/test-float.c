/* Host test for floats: reading literals and printing them (phase 2).
   Uses the C-double stand-in for the ROM math library in fp.c, which
   formats text with the ROM's FOUT rules. */
#include "environment.h"
#include "eval.h"
#include "fp.h"
#include "heap.h"
#include "lists.h"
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
  printf("\n%s (%d failure%s)\n", failures ? "FAILURES" : "ALL PASS",
         failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
