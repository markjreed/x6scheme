/*
 * Host test for deep recursion and the GC root stack.
 *
 * Regression: with a 32-slot root stack, (f 11)/(f 12) failed with
 * "Undefined symbol: n" or "Wrong argument type". Each level of non-tail
 * recursion pushes about 4 roots; past 32 the extra roots went unprotected,
 * and the first emergency GC in the deep part swept live call frames.
 * Now the stack is larger, overflow panics, and eval() returns et_depth
 * ("Recursion too deep") before the limit is reached.
 *
 * Build (from the repo root):
 *   cc -g -fsanitize=address,undefined -DHEAP_HOSTED -I. -Itests \
 *      -o test-depth tests/test-depth.c tests/host-builtins.c \
 *      eval.c environment.c heap.c lists.c read.c symbol.c types.c \
 *      prelude.c prelude_run.c argcheck.c
 */
#include "builtins.h"
#include "environment.h"
#include "eval.h"
#include "heap.h"
#include "lists.h"
#include "prelude.h"
#include "read.h"
#include "symbol.h"
#include "types.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

void chrout(unsigned char ch) { putchar(ch); }
void putstr(char *s) { fputs(s, stdout); }
void putln(char *s) { fputs(s, stdout); putchar('\n'); }
void putint(int v) { printf("%d", v); }
void debug_printf(char *fmt, ...) { (void)fmt; }
void debug_putc(char ch) { (void)ch; }
void debug_puts(char *s) { (void)s; }
void dump_ast(node_t *n, char l) { (void)n; (void)l; }
void panic(char *m) { fprintf(stderr, "PANIC: %s\n", m); exit(2); }

static int failures = 0;
static node_t *g_env;

static node_t *run(const char *src) {
  static char buf[512];
  node_t *expr, *result = nil;
  snprintf(buf, sizeof buf, "%s", src);
  gc(g_env);
  init_parser(buf);
  while ((expr = read_node())) {
    gc_push_root(expr);
    result = eval(expr, g_env);
    gc_pop_root();
    if (!result) return NULL;
  }
  return result;
}

static void expect_int(const char *src, long want) {
  node_t *r = run(src);
  if (!r || r->type != nt_integer || r->value.integer != want) {
    printf("FAIL %-28s -> ", src);
    if (r) print_node(r); else printf("error %d\n", (int)eval_error());
    printf("     (expected %ld)\n", want);
    failures++;
  } else {
    printf("ok   %-28s = %ld\n", src, want);
  }
}

static void expect_error(const char *src, error_t want) {
  node_t *r = run(src);
  if (r || eval_error() != want) {
    printf("FAIL %-28s -> ", src);
    if (r) print_node(r); else printf("error %d\n", (int)eval_error());
    printf("     (expected error %d)\n", (int)want);
    failures++;
  } else {
    printf("ok   %-28s = error %d\n", src, (int)want);
  }
}

int main(void) {
  g_env = make_env(nil);
  gc_set_base(g_env);
  load_builtins(g_env);
  eval_init();
  if (run_prelude(g_env) != et_ok) {
    printf("prelude load failed\n");
    return 1;
  }
  gc_seal_request();   /* as the REPL does */
  gc(g_env);

  run("(define f (lambda (n) (if (< n 2) n (+ (f (- n 2)) (f (- n 1))))))");
  run("(define d (lambda (n) (if (= n 0) 0 (+ 1 (d (- n 1))))))");

  /* The original failures: enough allocation to force an emergency GC
     while about 50 roots are live. */
  expect_int("(f 11)", 89);
  expect_int("(f 12)", 144);
  expect_int("(f 15)", 610);
  run("(define (fib n) (if (< n 2) n (+ (fib (- n 1)) (fib (- n 2)))))");  /* not in the prelude since v0.17.1 */
  expect_int("(fib 12)", 144);

  /* Deep, but within the limit (the X16's own limit is about 28 levels;
     the host has only the root-stack guard). */
  expect_int("(d 30)", 30);

  /* Too deep: a clean error, not a panic or corruption. */
  expect_error("(d 1000)", et_depth);

  /* The root stack was unwound by the error: everything still works. */
  expect_int("(+ 1 2)", 3);
  expect_int("(f 12)", 144);
  expect_int("(d 30)", 30);

  printf("\n%s (%d failure%s)\n", failures ? "FAILURES" : "ALL PASS",
         failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
