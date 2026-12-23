/*
 * Host test for rest parameters: (lambda (a . rest) ...), (lambda args ...)
 * and (defmacro name (a . rest) ...), plus when/unless written with them.
 *
 * Build (from the repo root):
 *   cc -g -fsanitize=address,undefined -DHEAP_HOSTED -I. -Itests \
 *      -o test-rest tests/test-rest.c \
 *      eval.c environment.c heap.c lists.c read.c symbol.c types.c \
 *      prelude.c prelude_run.c argcheck.c
 */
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
static node_t *b_add(node_t *a) {
  node_t *p;
  integer_t r = 0;
  for (p = a; !nilp(p); p = cdr(p)) r += car(p)->value.integer;
  return make_integer_node(r);
}
static node_t *b_sub(node_t *a) {
  return make_integer_node(car(a)->value.integer - cadr(a)->value.integer);
}
static node_t *b_gt(node_t *a) {
  return car(a)->value.integer > cadr(a)->value.integer ? true : nil;
}
static node_t *b_cons(node_t *a) { return cons(car(a), cadr(a)); }
static node_t *b_list(node_t *a) { return a; }  /* args list is already fresh */
static node_t *b_car(node_t *a) { return nilp(car(a)) ? nil : caar(a); }
static node_t *b_cdr(node_t *a) { return nilp(car(a)) ? nil : cdar(a); }
static node_t *b_void(node_t *a) { (void)a; return unspecified; }

static void load_builtins(node_t *env) {
  make_binding(env, make_symbol_node("nil"), nil);
  true = make_symbol_node("#t"); gc_push_root(true);
  make_binding(env, make_symbol_node("true"), true); gc_pop_root();
  intern_builtin("+", b_add);
  intern_builtin("-", b_sub);
  intern_builtin(">", b_gt);
  intern_builtin("cons", b_cons);
  intern_builtin("list", b_list);
  intern_builtin("car", b_car);
  intern_builtin("cdr", b_cdr);
  intern_builtin("void", b_void);
}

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
  if (parse_error() != et_ok) return NULL;
  return result;
}

static void expect_str(const char *src, const char *want) {
  node_t *r = run(src);
  char buf[256];
  FILE *f, *save;
  if (!r) {
    printf("FAIL %-40s -> error %d\n", src, (int)eval_error());
    failures++;
    return;
  }
  f = fmemopen(buf, sizeof buf, "w");
  save = stdout; stdout = f; print_node(r); fflush(f); stdout = save;
  fclose(f);
  buf[strcspn(buf, "\n")] = 0;
  if (strcmp(buf, want)) {
    printf("FAIL %-40s -> %s (expected %s)\n", src, buf, want);
    failures++;
  } else {
    printf("ok   %-40s = %s\n", src, buf);
  }
}

static void expect_err(const char *src, error_t want) {
  node_t *r = run(src);
  if (r || eval_error() != want) {
    printf("FAIL %-40s -> expected error %d, got %d\n", src, (int)want,
           r ? -1 : (int)eval_error());
    failures++;
  } else {
    printf("ok   %-40s = error %d\n", src, (int)want);
  }
}

static void expect_unspecified(const char *src) {
  node_t *r = run(src);
  if (r != unspecified) {
    printf("FAIL %-40s -> not unspecified\n", src);
    failures++;
  } else {
    printf("ok   %-40s = unspecified\n", src);
  }
}

int main(void) {
  g_env = make_env(nil);
  gc_set_base(g_env);
  load_builtins(g_env);
  eval_init();

  /* --- lambdas --- */
  run("(define all (lambda args args))");
  expect_str("(all)", "nil");
  expect_str("(all 1)", "(1)");
  expect_str("(all 1 2 3)", "(1 2 3)");
  run("(define tail (lambda (a . rest) rest))");
  expect_str("(tail 1)", "nil");
  expect_str("(tail 1 2 3)", "(2 3)");
  run("(define two (lambda (a b . rest) (list a b rest)))");
  expect_str("(two 1 2)", "(1 2 nil)");
  expect_str("(two 1 2 3 4)", "(1 2 (3 4))");
  expect_err("(two 1)", et_arity);
  expect_err("(tail)", et_arity);
  /* rest args are evaluated like any others */
  expect_str("(tail 0 (+ 1 1) (+ 2 2))", "(2 4)");
  /* fixed-arity functions are unchanged */
  run("(define fixed (lambda (a b) (+ a b)))");
  expect_str("(fixed 1 2)", "3");
  expect_err("(fixed 1)", et_arity);
  expect_err("(fixed 1 2 3)", et_arity);
  /* anonymous variadic lambda in operator position */
  expect_str("((lambda (x . ys) (cons x ys)) 1 2 3)", "(1 2 3)");
  /* a variadic sum, recursing through the rest list */
  run("(define sum (lambda xs (if (car xs) (+ (car xs) (apply-sum (cdr xs))) 0)))");
  run("(define apply-sum (lambda (l) (if (car l) (+ (car l) (apply-sum (cdr l))) 0)))");
  expect_str("(sum 1 2 3 4 5)", "15");
  /* a malformed formals list */
  run("(define bad (lambda (a . 5) a))");
  expect_err("(bad 1)", et_syntax);

  /* --- macros --- */
  run("(defmacro when (c . body) `(if ,c (begin ,@body)))");
  run("(defmacro unless (c . body) `(if ,c (void) (begin ,@body)))");
  run("(define x 0)");
  expect_str("(when true (set! x 1) (set! x (+ x 1)) x)", "2");
  expect_unspecified("(when nil (set! x 99))");
  expect_str("x", "2");                 /* the false branch didn't run */
  expect_str("(unless nil (set! x 10) (+ x 5))", "15");
  expect_unspecified("(unless true (set! x 99))");
  expect_str("x", "10");
  expect_err("(when)", et_arity);       /* c is required */
  /* when in tail position of a loop: TCO through the macro and begin */
  run("(define loop (lambda (n) (when (> n 0) (set! x n) (loop (- n 1)))))");
  expect_unspecified("(loop 3000)");
  expect_str("x", "1");
  /* heavy expansion churn survives GC */
  run("(define g (lambda (n acc) (if (> n 0) (when true (g (- n 1) (+ acc 2))) acc)))");
  expect_str("(g 4000 0)", "8000");

  /* --- GC: data nested deeply in the car. Marking recurses into cars
     only so far; finish_marking rescans for the rest. --- */
  {
    node_t *t;
    int k;
    run("(define (nest n x) (if (> n 0) (nest (- n 1) (list x)) x))");
    run("(define deep (nest 600 1))");
    for (k = 0; k < 3; k++) {
      gc(g_env);
      run("(nest 300 2)");               /* allocate over the freed blocks */
    }
    gc(g_env);
    t = run("deep");
    for (k = 0; t && t->type == nt_pair && nilp(cdr(t)); t = car(t))
      ++k;
    if (k != 600 || !t || t->type != nt_integer || t->value.integer != 1) {
      printf("FAIL 600 levels of car nesting survive collection (%d)\n", k);
      failures++;
    } else {
      printf("ok   600 levels of car nesting survive collection\n");
    }
    run("(set! deep nil)");                /* free its 600 blocks for the tests below */
  }
  /* --- reader: long lists. read_list used to recurse once per element
     (and push a GC root each time), so a long list overran the stack. --- */
  {
    static char src[4096];
    struct { const char *src; error_t err; } bad[] = {
      { "(1 2 . 3 4)", et_syntax }, { "(1 . )", et_syntax },
      { "(1 2", et_incomplete }, { "(1 (2 3)", et_incomplete },
    };
    node_t *e, *t;
    int n, k, i;
    for (i = 0; i < 2; i++) {          /* a proper list, then a dotted one */
      strcpy(src, "(");
      for (n = 0; n < 600; ++n)
        sprintf(src + strlen(src), "%d ", n);
      strcat(src, i ? ". 7)" : ")");
      init_parser(src);
      e = read_node();
      for (k = 0, t = e; t && t->type == nt_pair; t = cdr(t), ++k)
        if (car(t)->type != nt_integer || car(t)->value.integer != k)
          break;
      if (!e || k != 600 || !t ||
          (i ? t->type != nt_integer || t->value.integer != 7 : !nilp(t))) {
        printf("FAIL 600-element %s list (%d elements read)\n",
               i ? "dotted" : "proper", k);
        failures++;
      } else {
        printf("ok   600-element %s list\n", i ? "dotted" : "proper");
      }
    }
    for (i = 0; i < (int)(sizeof bad / sizeof bad[0]); i++) {
      init_parser((char *)bad[i].src);
      e = read_node();
      if (e || parse_error() != bad[i].err) {
        printf("FAIL read %-12s -> expected error %d, got %d\n", bad[i].src,
               (int)bad[i].err, e ? -1 : (int)parse_error());
        failures++;
      } else {
        printf("ok   read %-12s = error %d\n", bad[i].src, (int)bad[i].err);
      }
    }
    /* deep nesting stops with et_depth instead of overflowing a stack */
    for (i = 0; i < 2; i++) {
      int d = i ? 400 : 30;
      memset(src, '(', d);
      memset(src + d, ')', d);
      src[2 * d] = 0;
      init_parser(src);
      e = read_node();
      if (i ? (e || parse_error() != et_depth) : !e) {
        printf("FAIL %d levels of nesting -> %s\n", d, e ? "read" : "error");
        failures++;
      } else {
        printf("ok   %d levels of nesting %s\n", d,
               i ? "is too deep" : "read");
      }
    }
    memset(src, '\'', 400);            /* quote prefixes nest the same way */
    strcpy(src + 400, "x");
    init_parser(src);
    if (read_node() || parse_error() != et_depth) {
      printf("FAIL 400 nested quotes\n");
      failures++;
    } else {
      printf("ok   400 nested quotes are too deep\n");
    }
    expect_str("'(1 2 . (3 4))", "(1 2 3 4)");
    expect_str("'(1 (2 . 3) . 4)", "(1 (2 . 3) . 4)");
    expect_str("'()", "nil");
  }
  /* --- reader: symbol names longer than its 80-byte buffer ---
     read_symbol used to write its NUL one byte past the buffer for an
     80-character name, and split a longer one into two symbols. */
  {
    static char src[256];
    int n;
    for (n = 78; n <= 82; ++n) {
      node_t *e;
      memset(src, 'a', n);
      strcpy(src + n, " b");           /* a delimiter, then another token */
      init_parser(src);
      e = read_node();
      if (n <= 79 ? !(e && e->type == nt_symbol &&
                      strlen(sym_name(e)) == (size_t)n)
                  : (e || parse_error() != et_range)) {
        printf("FAIL %d-character symbol -> %s\n", n,
               e ? "a node" : "error");
        failures++;
      } else {
        printf("ok   %d-character symbol %s\n", n,
               n <= 79 ? "read" : "is a range error");
      }
    }
    /* the same limit inside |...| */
    memset(src, 'x', 85);
    src[0] = '|';
    strcpy(src + 85, "|");
    init_parser(src);
    if (read_node() || parse_error() != et_range) {
      printf("FAIL 84-character |...| symbol\n");
      failures++;
    } else {
      printf("ok   84-character |...| symbol is a range error\n");
    }
  }

  printf("\n%s (%d failure%s)\n", failures ? "FAILURES" : "ALL PASS",
         failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
