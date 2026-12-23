/* Host test for the permanent region: library code sealed by gc_seal_request()
   + gc() stays valid across collections, including when it is written to
   (define/set! on a sealed binding, a displacing macro in sealed code) and
   when the remembered set overflows and the region is unsealed. */
#include "environment.h"
#include "eval.h"
#include "heap.h"
#include "page.h"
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
static node_t *b_add(node_t *a){integer_t r=0;node_t*p;for(p=a;!nilp(p);p=cdr(p))r+=car(p)->value.integer;return make_integer_node(r);}
static node_t *b_sub(node_t *a){return make_integer_node(car(a)->value.integer-cadr(a)->value.integer);}
static node_t *b_gt(node_t *a){return car(a)->value.integer>cadr(a)->value.integer?true:nil;}
static node_t *b_cons(node_t *a){return cons(car(a),cadr(a));}
static node_t *b_car(node_t *a){return car(car(a));}
static node_t *b_cdr(node_t *a){return cdr(car(a));}
static node_t *b_list(node_t *a){return a;}  /* args list is already fresh */
static node_t *b_eqp(node_t *a){return car(a)==cadr(a)?true:nil;}
static node_t *b_gensym(node_t *a){(void)a;return symbol_node(gensym());}
void load_builtins(node_t *env) {
  make_binding(env, make_symbol_node("nil"), nil);
  true = make_symbol_node("#t"); gc_push_root(true);  /* root across the next allocation */
  make_binding(env, make_symbol_node("true"), true); gc_pop_root();
  intern_builtin("+", b_add);
  intern_builtin("-", b_sub);
  intern_builtin(">", b_gt);
  intern_builtin("cons", b_cons);
  intern_builtin("list", b_list);
  intern_builtin("car", b_car);
  intern_builtin("cdr", b_cdr);
  intern_builtin("eq?", b_eqp);
  intern_builtin("gensym", b_gensym);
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
    printf("FAIL %-40s -> ", src);
    if (r) print_node(r); else printf("error %d", (int)eval_error());
    printf("  (expected %ld)\n", want);
    failures++;
  } else {
    printf("ok   %-40s = %ld\n", src, want);
  }
}

static void seal(void) { gc_seal_request(); gc(g_env); }
int main(void) {
  char src[80];
  int i;
  g_env = make_env(nil); gc_set_base(g_env);
  page_enable(0);          /* this test is about the write barrier: the library stays in the heap */
  load_builtins(g_env);
  eval_init();
  /* "Library": globals, a macro, and functions using it, plus 40 variables
     for the overflow case. */
  run("(defmacro when (c . body) `(if ,c (begin ,@body)))");
  run("(define counter 0)");
  run("(define (usemac n) (when (> n 0) (+ n 1)))");
  run("(define (usemac2 n) (when (> n 0) (+ n 2)))");
  run("(define (churn n) (if (> n 0) (begin (cons n n) (churn (- n 1))) 0))");
  for (i = 0; i < 40; i++) {
    sprintf(src, "(define g%d 0)", i);
    run(src);
  }
  seal();
  expect_int("(churn 4000)", 0);                 /* many collections */
  expect_int("(usemac 5)", 6);                   /* expands sealed code */
  expect_int("(churn 4000)", 0);
  expect_int("(usemac 5)", 6);                   /* the expansion survived */
  expect_int("(usemac2 5)", 7);
  expect_int("(churn 4000)", 0);
  expect_int("(usemac2 6)", 8);
  run("(set! counter (cons 3 4))");              /* young value, sealed binding */
  expect_int("(churn 4000)", 0);
  expect_int("(+ (car counter) (cdr counter))", 7);
  run("(define later (list 10 20 30))");         /* new global after the seal */
  expect_int("(churn 4000)", 0);
  expect_int("(+ (car later) (car (cdr (cdr later))))", 40);
  run("(define (later-fn n) (+ n (car later)))");
  expect_int("(churn 4000)", 0);
  expect_int("(later-fn 5)", 15);
  /* More sealed bindings written than the remembered set holds: the region
     is unsealed, everything still works, and the next gc() reseals. */
  for (i = 0; i < 40; i++) {
    sprintf(src, "(set! g%d (cons %d %d))", i, i, i + 100);
    run(src);
  }
  expect_int("(churn 4000)", 0);
  for (i = 0; i < 40; i += 13) {
    sprintf(src, "(+ (car g%d) (cdr g%d))", i, i);
    expect_int(src, 2 * i + 100);
  }
  expect_int("(churn 4000)", 0);
  expect_int("(+ (car g39) (cdr g39))", 178);
  seal();                                        /* promote the survivors */
  printf("%d blocks free after the second seal\n", blocks_available());
  expect_int("(churn 300)", 0);
  expect_int("(+ (car g0) (cdr g0))", 100);
  expect_int("(+ (car g39) (cdr g39))", 178);
  expect_int("(usemac 9)", 10);
  expect_int("(+ (car counter) (cdr counter))", 7);
  expect_int("(later-fn 1)", 11);
  printf("%s: %d failure(s)\n", failures ? "FAIL" : "ok", failures);
  return failures ? 1 : 0;
}
