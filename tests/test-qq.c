/* Host test for quasiquote (` , ,@ reader shortcuts) and gensym. */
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

/* tiny builtin set */
static node_t *b_add(node_t *a){node_t*r=make_integer_node(0),*p;for(p=a;!nilp(p);p=cdr(p))r->value.integer+=car(p)->value.integer;return r;}
static node_t *b_sub(node_t *a){return make_integer_node(car(a)->value.integer-cadr(a)->value.integer);}
static node_t *b_gt(node_t *a){return car(a)->value.integer>cadr(a)->value.integer?true:nil;}
static node_t *b_cons(node_t *a){return cons(car(a),cadr(a));}
static node_t *b_list(node_t *a){return a;}  /* args list is already fresh */
static node_t *b_car(node_t *a){return car(car(a));}
static node_t *b_cdr(node_t *a){return cdr(car(a));}
static node_t *b_eq(node_t *a){return car(a)==cadr(a)?true:nil;}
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
  intern_builtin("eq?", b_eq);
  intern_builtin("car", b_car);
  intern_builtin("cdr", b_cdr);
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

/* Compare the printed form of the result. */
static void expect_str(const char *src, const char *want) {
  node_t *r = run(src);
  char buf[256];
  FILE *f;
  if (!r) { printf("FAIL %-34s -> error %d\n", src, (int)eval_error()); failures++; return; }
  f = fmemopen(buf, sizeof buf, "w");
  { FILE *save = stdout; stdout = f; print_node(r); fflush(f); stdout = save; }
  fclose(f);
  buf[strcspn(buf, "\n")] = 0;
  if (strcmp(buf, want)) { printf("FAIL %-34s -> %s (expected %s)\n", src, buf, want); failures++; }
  else printf("ok   %-34s = %s\n", src, buf);
}
static void expect_err(const char *src, error_t want) {
  node_t *r = run(src);
  if (r || eval_error() != want) { printf("FAIL %-34s -> expected error %d, got %d\n", src, (int)want, (int)eval_error()); failures++; }
  else printf("ok   %-34s -> error %d\n", src, (int)want);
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

  run("(define x 5)");
  run("(define l '(1 2 3))");
  /* compound operators and the dotted-pair reader (needed below) */
  expect_int("((lambda (n) (+ n 1)) 41)", 42);
  expect_int("(((lambda (a) (lambda (b) (+ a b))) 3) 4)", 7);
  expect_str("'(1 . 2)", "(1 . 2)");
  expect_str("'(1 2 . 3)", "(1 2 . 3)");
  /* anonymous closure in a tail loop survives GC (it is only rooted by eval) */
  run("(define spin (lambda (n) (if (> n 0) ((lambda (m) (spin m)) (- n 1)) 0)))");
  expect_int("(spin 3000)", 0);
  /* reader shortcuts */
  expect_str("'`(a ,b ,@c)", "(quasiquote (a (unquote b) (unquote-splicing c)))");
  /* atoms and plain templates */
  expect_str("`a", "a");
  expect_int("`7", 7);
  expect_str("`(a b c)", "(a b c)");
  expect_str("`()", "nil");
  expect_int("`,x", 5);
  /* unquote */
  expect_str("`(a ,x)", "(a 5)");
  expect_str("`(1 ,(+ x 1) 9)", "(1 6 9)");
  expect_str("`((nested ,x) y)", "((nested 5) y)");
  expect_str("`(a (b (c ,x)))", "(a (b (c 5)))");
  /* unquote-splicing: first, middle, last, only, empty */
  expect_str("`(,@l ,x)", "(1 2 3 5)");
  expect_str("`(a ,@l b)", "(a 1 2 3 b)");
  expect_str("`(,x ,@l)", "(5 1 2 3)");
  expect_str("`(,@l)", "(1 2 3)");
  expect_str("`(a ,@'() b)", "(a b)");
  expect_str("`(,@'())", "nil");
  expect_str("`(,@l ,@l)", "(1 2 3 1 2 3)");
  expect_str("`(1 ,(+ x 1) ,@(list 7 8) 9)", "(1 6 7 8 9)");
  /* splicing the last element must not disturb the spliced list */
  run("(define m `(0 ,@l))");
  expect_str("l", "(1 2 3)");
  expect_str("m", "(0 1 2 3)");
  /* non-last splices are copied, so l is unchanged after appending */
  run("(define m2 `(,@l 4))");
  expect_str("l", "(1 2 3)");
  /* dotted tail */
  expect_str("`(a . ,x)", "(a . 5)");
  expect_str("`(a b . ,l)", "(a b 1 2 3)");
  /* unchanged templates are shared, not copied */
  run("(define tmpl (lambda () `(a b c)))");
  expect_str("(eq? (tmpl) (tmpl))", "#t");
  run("(define tmpl2 (lambda () `(a (b c) ,x)))");
  expect_str("(eq? (car (cdr (tmpl2))) (car (cdr (tmpl2))))", "#t");
  /* errors */
  expect_err("`(,@x)", et_type);
  expect_err("`(a (unquote-splicing))", et_arity);
  expect_err("`(a (unquote 1 2))", et_arity);
  expect_err("`(a ,y-undefined)", et_undefined);
  /* gensym */
  run("(define g1 (gensym))");
  run("(define g2 (gensym))");
  expect_str("(eq? g1 g2)", "nil");
  expect_str("(eq? g1 g1)", "#t");
  expect_str("g1", "#:g1");
  expect_str("(eq? g1 '#:g1)", "nil");   /* uninterned: no typed symbol matches */
  /* a gensym-based macro: no variable capture */
  run("(defmacro swap! (a b) ((lambda (tmp) `((lambda (,tmp) (set! ,a ,b) (set! ,b ,tmp)) ,a)) (gensym)))");
  run("(define p 1)"); run("(define q 2)");
  run("(swap! p q)");
  expect_str("(list p q)", "(2 1)");
  run("(define tmp 10)"); run("(define r 20)");
  run("(swap! tmp r)");              /* would break if the macro used a plain 'tmp' */
  expect_str("(list tmp r)", "(20 10)");
  /* quasiquote macro in a tail loop (expansion + GC churn) */
  run("(defmacro my-when (c body) `(if ,c ,body nil))");
  run("(define count (lambda (n acc) (if (> n 0) (my-when true (count (- n 1) (+ acc 1))) acc)))");
  expect_int("(count 3000 0)", 3000);
  printf("\n%s (%d failure%s)\n", failures ? "FAILURES" : "ALL PASS",
         failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
