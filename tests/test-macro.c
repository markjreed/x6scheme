/* Host test for defmacro / macro expansion. */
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
static node_t *b_sub(node_t *a){return make_integer_node(car(a)->value.integer-cadr(a)->value.integer);}
static node_t *b_gt(node_t *a){return car(a)->value.integer>cadr(a)->value.integer?true:nil;}
static node_t *b_cons(node_t *a){return cons(car(a),cadr(a));}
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

  /* basic expansion: args are NOT evaluated, expansion is */
  run("(defmacro my-when (c body) (list 'if c body nil))");
  expect_int("(my-when true 5)", 5);
  expect_nil("(my-when nil 5)");
  /* unevaluated args: an erroring/side-effecting arg in the dead branch must not run */
  run("(define x 0)");
  run("(my-when nil (set! x 99))");
  expect_int("x", 0);
  /* macro returns its name when defined */
  run("(defmacro swap-args (a b) (list '+ b a))");
  expect_int("(swap-args 1 2)", 3);
  /* macro using another macro (expansion contains a macro call) */
  run("(defmacro unless2 (c body) (list 'my-when (list 'if c 'nil 'true) body))");
  expect_int("(unless2 nil 7)", 7);
  expect_nil("(unless2 true 7)");
  /* macro inside a function body, and its expansion sees the local env */
  run("(define f (lambda (n) (my-when (> n 0) (+ n 100))))");
  expect_int("(f 5)", 105);
  expect_nil("(f 0)");
  /* TCO through a macro in tail position: depth far beyond C stack/root stack */
  run("(define loop (lambda (n) (my-when (> n 0) (loop (- n 1)))))");
  expect_nil("(loop 3000)");
  run("(define count (lambda (n acc) (if (> n 0) (my-when true (count (- n 1) (+ acc 1))) acc)))");
  expect_int("(count 3000 0)", 3000);
  /* arity errors */
  { node_t *r = run("(my-when true)"); if (r || eval_error() != et_arity) { printf("FAIL macro arity\n"); failures++; } else printf("ok   macro arity error\n"); }
  /* heavy expansion churn survives GC (heap is far smaller than total allocation) */
  run("(define g (lambda (n acc) (if (> n 0) (my-when true (g (- n 1) (+ acc 2))) acc)))");
  expect_int("(g 4000 0)", 8000);
  /* --- displacement: each use site is expanded only once --- */
  /* a macro that counts its own expansions */
  run("(define n-exp 0)");
  run("(defmacro counted (x) (set! n-exp (+ n-exp 1)) x)");
  run("(define f1 (lambda (a) (counted (+ a 1))))");
  expect_int("(f1 1)", 2);
  expect_int("(f1 2)", 3);
  expect_int("(f1 3)", 4);
  expect_int("n-exp", 1);                 /* expanded once, run three times */
  run("(define f2 (lambda () (counted 7)))"); /* a new use site expands again */
  expect_int("(f2)", 7);
  expect_int("n-exp", 2);
  /* an atom expansion becomes (begin atom) */
  run("(defmacro k42 () 42)");
  run("(define f3 (lambda () (k42)))");
  expect_int("(f3)", 42);
  expect_int("(f3)", 42);
  /* an expansion that is another macro call is displaced in turn */
  run("(set! n-exp 0)");
  run("(defmacro outer (x) (list 'counted x))");
  run("(define f4 (lambda (a) (outer (+ a 10))))");
  expect_int("(f4 1)", 11);
  expect_int("(f4 2)", 12);
  expect_int("n-exp", 1);
  /* expansions sharing the argument list (a trailing ,@ is shared) */
  run("(defmacro progn args `(begin ,@args))");
  run("(define f5 (lambda (a) (progn (+ a 1) (+ a 2))))");
  expect_int("(f5 1)", 3);
  expect_int("(f5 5)", 7);
  /* a nested macro call inside a template is displaced inside the template;
     later expansions at other sites must still be right */
  run("(set! n-exp 0)");
  run("(defmacro wrap (x) `(begin (counted 1) ,x))");
  run("(define f6 (lambda (a) (wrap (+ a 100))))");
  expect_int("(f6 1)", 101);
  expect_int("(f6 2)", 102);
  run("(define f7 (lambda () (wrap 9)))");
  expect_int("(f7)", 9);
  expect_int("(f7)", 9);
  /* gensym runs once per use site, so the same symbol every time */
  run("(defmacro fresh () (list 'quote (gensym)))");
  run("(define f8 (lambda () (fresh)))");
  expect_int("(if (eq? (f8) (f8)) 1 0)", 1);
  expect_int("(if (eq? (f8) (fresh)) 1 0)", 0);   /* a different site */
  /* redefining a macro doesn't change code that has already run */
  run("(defmacro ver () 1)");
  run("(define f9 (lambda () (ver)))");
  expect_int("(f9)", 1);
  run("(defmacro ver () 2)");
  expect_int("(f9)", 1);
  run("(define f10 (lambda () (ver)))");
  expect_int("(f10)", 2);
  printf("\n%s (%d failure%s)\n", failures ? "FAILURES" : "ALL PASS",
         failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
