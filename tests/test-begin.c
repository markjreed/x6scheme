/* Host test for the (begin ...) special form. */
#include "environment.h"
#include "eval.h"
#include "heap.h"
#include "lists.h"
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

node_t *true;

/* tiny builtin set */
static node_t *b_add(node_t *a){node_t*r=make_integer_node(0),*p;for(p=a;!nilp(p);p=cdr(p))r->value.integer+=car(p)->value.integer;return r;}
void load_builtins(node_t *env) {
  make_binding(env, make_symbol_node("nil"), nil);
  true = make_symbol_node("#t"); gc_push_root(true);  /* root across the next allocation */
  make_binding(env, make_symbol_node("true"), true); gc_pop_root();
  intern_builtin("+", b_add);
}

static int failures = 0;
static node_t *g_env;

static node_t *run(const char *src) {
  node_t *expr, *result = nil;
  gc(g_env);
  init_parser((char *)src);
  while ((expr = read_node())) {
    gc_push_root(expr); result = eval(expr, g_env); gc_pop_root();
    if (!result) return NULL;
  }
  if (parse_error() != et_ok) return NULL;
  return result;
}

static void expect_int(const char *src, long want) {
  node_t *r = run(src);
  if (!r || r->type != nt_integer || r->value.integer != want) {
    printf("FAIL %-34s -> ", src);
    if (r) print_node(r); else printf("error %d\n", (int)eval_error());
    printf("     (expected %ld)\n", want);
    failures++;
  } else {
    printf("ok   %-34s = %ld\n", src, want);
  }
}

static void expect_nil(const char *src) {
  node_t *r = run(src);
  if (!r || !nilp(r)) { printf("FAIL %-34s -> not nil\n", src); failures++; }
  else printf("ok   %-34s = nil\n", src);
}

int main(void) {
  g_env = make_env(nil); gc_set_base(g_env);
  load_builtins(g_env);
  eval_init();

  expect_int("(begin 1 2 3)", 3);          /* returns last */
  expect_int("(begin (+ 1 1))", 2);         /* single form */
  expect_nil("(begin)");                    /* empty -> nil */
  expect_int("(begin 10 20 (+ 5 5))", 10);  /* last is evaluated */

  /* ordering + side effects: later set! wins, begin returns last value */
  run("(define x 0)");
  expect_int("(begin (set! x 1) (set! x 2) x)", 2);
  expect_int("x", 2);  /* side effects persisted */

  /* begin as a lambda body via multiple forms is already supported;
     begin lets us sequence inside a single-expression context like if */
  run("(define y 0)");
  expect_int("(if true (begin (set! y 7) y) 0)", 7);
  expect_int("y", 7);

  /* nested begin */
  expect_int("(begin (begin 1 2) (begin 3 4))", 4);

  printf("\n%s (%d failure%s)\n", failures ? "FAILURES" : "ALL PASS",
         failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
