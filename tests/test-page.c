/* Host test for code paging (page.c): bodies paged out at a seal, rebuilt
   on use, dropped again when unused, with macros, closures made by paged
   code, a full resident table, and redefinition. Uses the real prelude. */
#include "environment.h"
#include "eval.h"
#include "fp.h"
#include "heap.h"
#include "lists.h"
#include "numbers.h"
#include "prelude.h"
#include "page.h"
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
extern symbol_t *symbols;
/* gensym's counter (each call makes a symbol that is never freed) */
static int gensym_count(void) {
  return atoi(sym_name(symbol_node(gensym())) + 3);   /* "#:gN" */
}
static void seal(void) { gc_seal_request(); gc(g_env); }
/* two collections with no call in between: everything unused is dropped */
static void idle(void) { gc(g_env); gc(g_env); }
static void check(int ok, const char *what) {
  if (ok) printf("ok   %s\n", what);
  else { printf("FAIL %s\n", what); failures++; }
}
int main(void) {
  char src[600];
  int i, before, syms;
  unsigned ins;
  g_env = make_env(nil); gc_set_base(g_env);
  load_builtins(g_env);
  intern_builtin("+", builtin_add);
  intern_builtin("-", builtin_sub);
  intern_builtin("*", builtin_mul);
  intern_builtin("<", builtin_lt);
  intern_builtin("=", builtin_eq);
  intern_builtin(">", builtin_gt);
  eval_init();
  if (run_prelude(g_env) != et_ok) { printf("FATAL: prelude failed\n"); return 1; }
  seal();
  check(page_outs > 10, "the prelude's functions are paged out");
  check(page_resident_count() == 0, "nothing resident after the seal");
  /* a "library": functions, a macro, a function using the macro and do,
     a function returning a closure, 40 small functions */
  run("(defmacro twice (e) `(begin ,e ,e))");
  run("(define (count-up n) (do ((i 0 (+ i 1)) (acc nil (cons i acc))) ((= i n) (length acc))))");
  run("(define (bump-twice x) (let ((v x)) (twice (set! v (+ v 1))) v))");
  run("(define (adder n) (lambda (x) (+ x n 0 0 0 0)))");
  run("(define (sum-list l) (if l (+ (car l) (sum-list (cdr l))) 0))");
  for (i = 0; i < 40; i++) {
    sprintf(src, "(define (k%d x) (+ x %d 0 0 0 0 0))", i, i);
    run(src);
  }
  before = (int)page_outs;
  seal();
  check((int)page_outs - before >= 44, "the library is paged out");
  ins = page_ins;
  expect("(count-up 10)", "10");
  check(page_ins > ins, "calling it pages its body in");
  ins = page_ins;
  expect("(count-up 20)", "20");
  check(page_ins == ins, "a resident body isn't rebuilt");
  idle();
  ins = page_ins;
  expect("(count-up 5)", "5");
  check(page_ins > ins, "an unused body is dropped, then rebuilt");
  /* macros inside paged code are expanded again after a rebuild; do must
     not make a new symbol each time */
  syms = gensym_count();
  for (i = 0; i < 5; i++) { idle(); expect("(count-up 3)", "3"); }
  check(gensym_count() == syms + 1, "rebuilding code with do makes no new symbols");
  expect("(bump-twice 5)", "7");
  idle();
  expect("(bump-twice 5)", "7");
  /* a closure made by paged code keeps working after its maker's body is dropped */
  run("(define add3 (adder 3))");
  idle();
  expect("(add3 4)", "7");
  idle();
  expect("(add3 10)", "13");
  expect("((adder 1) 1)", "2");
  /* more bodies in use at once than the resident table holds (32) */
  strcpy(src, "(list");
  for (i = 0; i < 40; i++) sprintf(src + strlen(src), " (k%d 0)", i);
  strcat(src, ")");
  expect("(+ (k0 0) (k39 0))", "39");
  {
    node_t *r = run(src);
    int n = 0, ok = 1;
    for (; r && !nilp(r); r = cdr(r), n++)
      if (car(r)->type != nt_integer || car(r)->value.integer != n) ok = 0;
    check(ok && n == 40, "40 paged functions in one expression");
  }
  /* churn while paged bodies are in use */
  expect("(sum-list (list (k1 0) (k2 0) (k3 0) (count-up 100) (k4 0)))", "110");
  /* redefining a paged function replaces it */
  run("(define (k5 x) 'new)");
  expect("(k5 0)", "new");
  seal();
  expect("(k5 0)", "new");
  idle();
  expect("(k5 0)", "new");
  expect("(k6 1)", "7");
  /* the prelude's own macros, paged */
  idle();
  expect("(let loop ((i 0) (s 0)) (if (= i 5) s (loop (+ i 1) (+ s i))))", "10");
  expect("(let* ((a 1) (b (+ a 1))) (* a b))", "2");
  expect("(do ((i 0 (+ i 1))) ((= i 3) 'done))", "done");
  /* nested do loops share the loop name safely */
  expect("(do ((i 0 (+ i 1)) (s 0 (+ s (do ((j 0 (+ j 1)) (t 0 (+ t j))) ((= j i) t))))) ((= i 5) s))", "10");
  /* paging off: everything still works */
  page_enable(0);
  seal();
  expect("(count-up 7)", "7");
  printf("\n%s (%d failure%s)\n", failures ? "FAILURES" : "ALL PASS",
         failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
