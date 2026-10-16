/*
 * Host-native end-to-end test for the baked-in prelude.
 *
 * Builds the interpreter core with HEAP_HOSTED (so the heap is a normal
 * array, not the cx16 $A000 window), loads the prelude, then evaluates a
 * handful of expressions that exercise the prelude functions and checks
 * the results. Run on the dev machine, not the X16.
 *
 * This provides its own minimal I/O/debug stubs so it doesn't need the
 * cbm.h-dependent nonstdio.c / debug.c.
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

/* --- minimal stubs normally provided by nonstdio.c / debug.c / panic.c --- */
void chrout(unsigned char ch) { putchar(ch); }
void putstr(char *s) { fputs(s, stdout); }
void putln(char *s) { fputs(s, stdout); putchar('\n'); }
void putlong(long v) { printf("%ld", v); }
void debug_printf(char *fmt, ...) { (void)fmt; }
void debug_putc(char ch) { (void)ch; }
void debug_puts(char *s) { (void)s; }
void dump_ast(node_t *n, char l) { (void)n; (void)l; }
void panic(char *m) { fprintf(stderr, "PANIC: %s\n", m); exit(2); }

static int failures = 0;

/* Evaluate a source string, return its result node (NULL on error). */
static node_t *run(node_t *env, const char *src) {
  node_t *expr, *result = nil;
  gc(env);   /* reclaim the previous expression's transient garbage,
                exactly as the REPL does once per line */
  init_parser((char *)src);
  while ((expr = read_node())) {
    result = eval(expr, env);
    if (!result)
      return NULL;
  }
  if (parse_error() != et_ok)
    return NULL;
  return result;
}

/* Check that 'src' evaluates to the integer 'want'. */
static void expect_int(node_t *env, const char *src, long want) {
  node_t *r = run(env, src);
  if (!r) {
    printf("FAIL %-28s -> error %d\n", src, (int)eval_error());
    failures++;
  } else if (r->type != nt_integer || r->value.integer != want) {
    printf("FAIL %-28s -> ", src);
    print_node(r);
    printf("     (expected %ld)\n", want);
    failures++;
  } else {
    printf("ok   %-28s = %ld\n", src, want);
  }
}

/* Check that 'src' evaluates to nil (our "false"). */
static void expect_nil(node_t *env, const char *src) {
  node_t *r = run(env, src);
  if (!r || !nilp(r)) {
    printf("FAIL %-28s -> not nil\n", src);
    failures++;
  } else {
    printf("ok   %-28s = nil\n", src);
  }
}

/* Check that 'src' evaluates to a non-nil (truthy) value. */
static void expect_true(node_t *env, const char *src) {
  node_t *r = run(env, src);
  if (!r || nilp(r)) {
    printf("FAIL %-28s -> nil/err\n", src);
    failures++;
  } else {
    printf("ok   %-28s = true\n", src);
  }
}

int main(void) {
  node_t *env = make_env(nil);
  load_builtins(env);
  eval_init();

  if (run_prelude(env) != et_ok) {
    printf("FATAL: prelude failed to load (error %d)\n", (int)eval_error());
    return 1;
  }
  printf("prelude loaded.\n\n");

  /* predicates and small helpers */
  expect_true(env, "(not nil)");
  expect_nil (env, "(not true)");
  expect_true(env, "(zero? 0)");
  expect_nil (env, "(zero? 5)");
  expect_int (env, "(inc 41)", 42);
  expect_int (env, "(dec 43)", 42);
  expect_int (env, "(abs -7)", 7);
  expect_int (env, "(abs 7)", 7);

  /* list accessors */
  expect_int (env, "(cadr '(10 20 30))", 20);
  expect_int (env, "(caddr '(10 20 30))", 30);
  expect_int (env, "(second '(10 20 30))", 20);
  expect_int (env, "(third '(10 20 30))", 30);

  /* list algorithms */
  expect_int (env, "(list-ref '(5 6 7 8) 2)", 7);
  expect_int (env, "(length (reverse '(1 2 3 4)))", 4);
  expect_int (env, "(car (reverse '(1 2 3)))", 3);
  expect_int (env, "(length (append '(1 2) '(3 4 5)))", 5);
  expect_int (env, "(car (map inc '(1 2 3)))", 2);
  expect_int (env, "(length (map inc '(1 2 3)))", 3);
  expect_int (env, "(length (filter positive? '(-1 2 -3 4)))", 2);
  expect_int (env, "(foldl + 0 '(1 2 3 4))", 10);
  expect_int (env, "(foldr + 0 '(1 2 3 4))", 10);
  expect_true(env, "(member 3 '(1 2 3 4))");
  expect_nil (env, "(member 9 '(1 2 3 4))");

  /* user-defined function still works alongside prelude */
  run(env, "(def sq (lambda (x) (* x x)))");
  expect_int (env, "(sq 9)", 81);
  expect_int (env, "(foldl + 0 (map sq '(1 2 3)))", 14);

  printf("\n%s (%d failure%s)\n",
         failures ? "FAILURES" : "ALL PASS",
         failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
