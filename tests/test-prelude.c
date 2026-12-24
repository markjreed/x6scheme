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
#include <string.h>

/* --- minimal stubs normally provided by nonstdio.c / debug.c / panic.c --- */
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

/* Evaluate a source string, return its result node (NULL on error). */
static node_t *run(node_t *env, const char *src) {
  node_t *expr, *result = nil;
  gc(env);   /* reclaim the previous expression's transient garbage,
                exactly as the REPL does once per line */
  init_parser((char *)src);
  while ((expr = read_node())) {
    gc_push_root(expr); result = eval(expr, env); gc_pop_root();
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

/* Check that 'src' evaluates to the symbol named 'want'. */
static void expect_sym(node_t *env, const char *src, const char *want) {
  node_t *r = run(env, src);
  if (!r || r->type != nt_symbol || strcmp(sym_name(r), want)) {
    printf("FAIL %-28s -> ", src);
    if (r) print_node(r); else printf("error %d\n", (int)eval_error());
    printf("     (expected %s)\n", want);
    failures++;
  } else {
    printf("ok   %-28s = %s\n", src, want);
  }
}
/* Check that 'src' fails with error 'want'. */
static void expect_err(node_t *env, const char *src, error_t want) {
  node_t *r = run(env, src);
  if (r || eval_error() != want) {
    printf("FAIL %-28s -> expected error %d, got %d\n", src, (int)want,
           (int)eval_error());
    failures++;
  } else {
    printf("ok   %-28s = error %d\n", src, (int)want);
  }
}
/* Check that 'src' evaluates to the unspecified value. */
static void expect_unspec(node_t *env, const char *src) {
  node_t *r = run(env, src);
  if (r != unspecified) {
    printf("FAIL %-28s -> not unspecified\n", src);
    failures++;
  } else {
    printf("ok   %-28s = unspecified\n", src);
  }
}
int main(void) {
  node_t *env = make_env(nil); gc_set_base(env);
  load_builtins(env);
  eval_init();

  if (run_prelude(env) != et_ok) {
    printf("FATAL: prelude failed to load (error %d)\n", (int)eval_error());
    return 1;
  }
  /* Informational, for tests/emu/measure.sh: the prelude's live footprint
     (collect first so only what the definitions keep is counted). The
     REPL seals the prelude here, so do the same. */
  gc_seal_request();
  gc(env);
  printf("prelude loaded. %d node blocks free after prelude\n\n",
         blocks_available());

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

  /* list algorithms (foldr/member were trimmed from the prelude to save
     heap — not tested here anymore) */
  expect_int (env, "(length (reverse '(1 2 3 4)))", 4);
  expect_int (env, "(car (reverse '(1 2 3)))", 3);
  expect_int (env, "(length (append '(1 2) '(3 4 5)))", 5);
  expect_int (env, "(car (map inc '(1 2 3)))", 2);
  expect_int (env, "(length (map inc '(1 2 3)))", 3);
  expect_int (env, "(length (filter positive? '(-1 2 -3 4)))", 2);
  expect_int (env, "(foldl + 0 '(1 2 3 4))", 10);
  /* map, filter, append, reverse are loops: long lists work (they used to
     recurse once per element and stop with "Recursion too deep") */
  run(env, "(define l1 (do ((i 0 (+ i 1)) (l nil (cons i l))) ((= i 200) l)))");
  expect_int (env, "(length (map inc l1))", 200);
  expect_int (env, "(car (map inc l1))", 200);
  expect_int (env, "(car (reverse (map inc l1)))", 1);
  expect_int (env, "(length (filter positive? l1))", 199);
  expect_int (env, "(length (append l1 l1))", 400);
  expect_int (env, "(car (reverse l1))", 0);
  expect_int (env, "(length (reverse l1))", 200);
  run(env, "(set! l1 nil)");
  expect_int (env, "(cdr (cdr (append '(1 2) 3)))", 3);   /* dotted result */
  expect_int (env, "(append nil 5)", 5);
  expect_nil (env, "(append nil nil)");
  expect_nil (env, "(reverse nil)");
  expect_err (env, "(append 5 '(1))", et_type);
  expect_err (env, "(append '(1 . 2) '(3))", et_type);
  expect_err (env, "(reverse '(1 . 2))", et_type);
  expect_err (env, "(reverse 5)", et_type);
  expect_err (env, "(reverse)", et_arity);
  expect_err (env, "(append '(1))", et_arity);
  expect_int (env, "(let ((a 1) (b 2)) (+ a b))", 3);       /* let uses map */
  expect_int (env, "(do ((i 0 (+ i 1)) (s 0 (+ s i))) ((= i 4) s))", 6);
  /* equal? */
  expect_true(env, "(equal? '(1 (2 3) . 4) '(1 (2 3) . 4))");
  expect_true(env, "(equal? '((a b) (c (d))) (list (list 'a 'b) (list 'c (list 'd))))");
  expect_nil (env, "(equal? '(1 2) '(1 2 3))");
  expect_nil (env, "(equal? '(1 2 3) '(1 2))");
  expect_nil (env, "(equal? '(1 (2 3)) '(1 (2 4)))");
  expect_nil (env, "(equal? '(1 . 2) '(1 2))");
  expect_true(env, "(equal? 1000 1000)");        /* separate integer nodes */
  expect_true(env, "(equal? 'a 'a)");
  expect_nil (env, "(equal? 'a 'b)");
  expect_true(env, "(equal? nil nil)");
  expect_nil (env, "(equal? nil '(1))");
  expect_nil (env, "(equal? '(1) nil)");
  expect_nil (env, "(equal? 1 'a)");
  expect_true(env, "(equal? car car)");
  expect_nil (env, "(equal? (lambda (x) x) (lambda (x) x))");   /* closures by identity */
  run(env, "(define l1 (do ((i 0 (+ i 1)) (l nil (cons i l))) ((= i 150) l)))");
  run(env, "(define l2 (do ((i 0 (+ i 1)) (l nil (cons i l))) ((= i 150) l)))");
  run(env, "(define l3 (do ((i 1 (+ i 1)) (l (list 7) (cons i l))) ((= i 150) l)))");
  expect_true(env, "(equal? l1 l2)");             /* long: the cdr is a tail call */
  expect_nil (env, "(equal? l1 l3)");             /* differs at the end only */
  run(env, "(define (nest n x) (if (= n 0) x (nest (- n 1) (list x))))");
  expect_true(env, "(equal? (nest 20 'x) (nest 20 'x))");
  expect_nil (env, "(equal? (nest 20 'x) (nest 20 'y))");
  expect_err (env, "(equal? 1)", et_arity);
  run(env, "(set! l1 nil)"); run(env, "(set! l2 nil)"); run(env, "(set! l3 nil)");
  /* take (v0.25.0) and null? (nil? before v0.24.0) */
  expect_int (env, "(length (take '(1 2 3) 2))", 2);
  expect_int (env, "(car (cdr (take '(1 2 3) 2)))", 2);
  expect_nil (env, "(take '(1 2 3) 0)");
  expect_nil (env, "(take '(1 2 3) -1)");
  expect_nil (env, "(take nil 2)");
  expect_int (env, "(length (take '(1 2 3) 5))", 3);
  expect_true(env, "(null? nil)");
  expect_nil (env, "(null? '(1))");
  expect_err (env, "(nil? nil)", et_undefined);
  /* edge cases for the list functions: empty lists, order, a long list
     (reverse used to recurse once per element) */
  expect_nil (env, "(reverse nil)");
  expect_nil (env, "(map inc nil)");
  expect_nil (env, "(filter positive? nil)");
  expect_nil (env, "(append nil nil)");
  expect_int (env, "(foldl + 7 nil)", 7);
  expect_int (env, "(car (append nil '(5 6)))", 5);
  expect_int (env, "(length (append '(1 2) nil))", 2);
  expect_int (env, "(car (cdr (reverse '(1 2 3))))", 2);
  expect_int (env, "(car (reverse '(1 2 3)))", 3);
  expect_int (env, "(foldl (lambda (a x) (- x a)) 0 '(1 2 3))", 2);
  run(env, "(define long (do ((i 0 (+ i 1)) (l nil (cons i l))) ((= i 150) l)))");
  expect_int (env, "(car (reverse long))", 0);
  expect_int (env, "(length (reverse long))", 150);
  expect_err (env, "(reverse 5)", et_type);
  expect_err (env, "(map inc 5)", et_type);

  /* and/or/cond (special forms in eval.c) */
  /* and: left to right, stops at the first false value */
  run(env, "(define z 0)");
  expect_sym (env, "(and)", "#t");
  expect_int (env, "(and 5)", 5);
  expect_int (env, "(and 1 2 3)", 3);
  expect_nil (env, "(and 1 nil 3)");
  expect_nil (env, "(and nil (set! z 99))");
  expect_int (env, "z", 0);                       /* not evaluated */
  /* or: first true value, rest not evaluated, first evaluated once */
  expect_nil (env, "(or)");
  expect_int (env, "(or 5)", 5);
  expect_int (env, "(or nil 7)", 7);
  expect_nil (env, "(or nil nil)");
  expect_int (env, "(or 1 (set! z 99))", 1);
  expect_int (env, "z", 0);                       /* not evaluated */
  run(env, "(define k 0)");
  expect_int (env, "(or (begin (set! k (+ k 1)) k) 9)", 1);
  expect_int (env, "k", 1);                       /* evaluated once */
  expect_int (env, "(or nil (and 1 2))", 2);
  /* or doesn't capture the caller's variables (the macro version used a
     helper with parameters x and more) */
  run(env, "(define x 'mine)");
  run(env, "(define more 'theirs)");
  expect_sym (env, "(or nil x)", "mine");
  expect_sym (env, "(or nil more)", "theirs");
  expect_int (env, "((lambda (x more) (or nil (+ x more))) 1 2)", 3);
  /* cond */
  expect_int (env, "(cond (nil 1) (true 2))", 2);
  expect_sym (env, "(cond ((> 1 2) 'a) ((< 1 2) 'b) (else 'c))", "b");
  expect_sym (env, "(cond ((> 1 2) 'a) (else 'c))", "c");
  expect_unspec(env, "(cond (nil 1))");           /* no match */
  expect_unspec(env, "(cond)");
  expect_int (env, "(cond (5))", 5);              /* test-only clause */
  expect_int (env, "(cond (nil) (7))", 7);
  expect_int (env, "(cond (true (set! z 1) (+ z 1)))", 2);  /* body forms */
  run(env, "(set! z 0)");
  expect_int (env, "(cond (true 1) ((set! z 99) 2))", 1);
  expect_int (env, "z", 0);                       /* later tests skipped */
  /* tail calls through each macro: deep loops, constant stack */
  run(env, "(define cl (lambda (n) (cond ((= n 0) 'done) (else (cl (- n 1))))))");
  expect_sym (env, "(cl 3000)", "done");
  run(env, "(define ol (lambda (n) (or (= n 0) (ol (- n 1)))))");
  expect_sym (env, "(ol 3000)", "#t");
  run(env, "(define al (lambda (n) (and true (if (= n 0) 'ok (al (- n 1))))))");
  expect_sym (env, "(al 3000)", "ok");
  /* list-ref (R7RS order: list, then index) */
  expect_int (env, "(list-ref '(10 20 30) 0)", 10);
  expect_int (env, "(list-ref '(10 20 30) 2)", 30);
  expect_nil (env, "(list-ref '(10 20 30) 3)");        /* past the end */
  run(env, "(define mklist (lambda (n acc) (if (= n 0) acc (mklist (- n 1) (cons n acc)))))");
  expect_int (env, "(list-ref (mklist 300 nil) 299)", 300);  /* tail recursion */
  /* nth: a macro for (list-ref list n) with the index first */
  expect_int (env, "(nth 0 '(10 20 30))", 10);
  expect_int (env, "(nth 2 '(10 20 30))", 30);
  expect_nil (env, "(nth 3 '(10 20 30))");             /* past the end */
  run(env, "(define nth-site (lambda (i) (nth i '(a b c))))");
  expect_sym (env, "(nth-site 1)", "b");                /* inside a lambda */
  expect_sym (env, "(nth-site 2)", "c");                /* displaced site */
  /* let (a prelude macro) */
  expect_int (env, "(let ((x 1) (y 2)) (+ x y))", 3);
  expect_int (env, "(let () 5)", 5);
  run(env, "(define lx 10)");
  expect_int (env, "(let ((lx 1) (ly lx)) ly)", 10);   /* inits use outer env */
  expect_int (env, "lx", 10);                          /* outer lx unchanged */
  expect_int (env, "(let ((a 1)) (set! a (+ a 1)) a)", 2);  /* body forms */
  expect_int (env, "(let ((a 1)) (let ((b (+ a 1))) (+ a b)))", 3);
  run(env, "(define mk (lambda (n) (let ((m (* n 2))) (lambda () m))))");
  expect_int (env, "((mk 4))", 8);                     /* closure over a let */
  expect_int (env, "((mk 5))", 10);                    /* same site, new values */
  run(env, "(define lp (lambda (n) (if (= n 0) 'done (let ((m (- n 1))) (lp m)))))");
  expect_sym (env, "(lp 3000)", "done");               /* tail call through let */
  /* define shorthand: (define (name . formals) body...) */
  expect_sym (env, "(define (sq2 x) (* x x))", "sq2");     /* returns the name */
  expect_int (env, "(sq2 5)", 25);
  run(env, "(define (add3 a b c) (+ a b c))");               /* def works too */
  expect_int (env, "(add3 1 2 3)", 6);
  run(env, "(define (fact n) (if (= n 0) 1 (* n (fact (- n 1)))))");
  expect_int (env, "(fact 7)", 5040);                      /* recursion */
  run(env, "(define (two-forms x) (set! x (+ x 1)) (* x 10))");
  expect_int (env, "(two-forms 4)", 50);                   /* body forms */
  run(env, "(define (cnt . xs) (length xs))");
  expect_int (env, "(cnt 1 2 3)", 3);                      /* all args */
  expect_int (env, "(cnt)", 0);
  run(env, "(define (first-of a . more) (list a (length more)))");
  expect_int (env, "(car (first-of 7 8 9))", 7);           /* dotted */
  expect_int (env, "(cadr (first-of 7 8 9))", 2);
  run(env, "(define (outer x) (define (inner y) (* y 2)) (inner x))");
  expect_int (env, "(outer 4)", 8);                        /* local define */
  expect_err (env, "inner", et_undefined);                 /* stayed local */
  expect_err (env, "(define (nobody x))", et_arity);       /* no body */
  expect_err (env, "(define (1 x) x)", et_type);           /* bad name */
  expect_err (env, "(define v 1 2)", et_arity);            /* plain form: 2 args */
  /* symbol? and pair? */
  expect_true(env, "(symbol? 'a)");
  expect_nil (env, "(symbol? 1)");
  expect_nil (env, "(symbol? nil)");
  expect_true(env, "(pair? '(1))");
  expect_nil (env, "(pair? nil)");
  /* let*: each init sees the earlier bindings */
  expect_int (env, "(let* ((x 1) (y (+ x 1)) (z (* y 3))) z)", 6);
  expect_int (env, "(let* () 5)", 5);
  expect_int (env, "(let* ((a 1)) a)", 1);
  run(env, "(define lx 10)");
  expect_int (env, "(let* ((lx 1) (ly lx)) ly)", 1);       /* sees the new lx */
  expect_int (env, "lx", 10);                               /* outer unchanged */
  expect_int (env, "(let* ((a 1)) (set! a (+ a 1)) a)", 2);
  run(env, "(define (ls n) (let* ((m (+ n 1)) (k (* m 2))) k))");
  expect_int (env, "(ls 1)", 4);
  expect_int (env, "(ls 2)", 6);                            /* displaced site */
  run(env, "(define (lsl n) (if (= n 0) 'done (let* ((m (- n 1))) (lsl m))))");
  expect_sym (env, "(lsl 3000)", "done");                   /* tail call */
  /* named let */
  expect_int (env, "(let loop ((i 0) (acc 0)) (if (= i 5) acc (loop (+ i 1) (+ acc i))))", 10);
  expect_sym (env, "(let lp ((i 3000)) (if (= i 0) 'done (lp (- i 1))))", "done");  /* tail */
  run(env, "(define v 7)");
  expect_int (env, "(let v ((n v)) (if (= n 0) 0 n))", 7);   /* init sees the outer v */
  expect_int (env, "(let () 5)", 5);                         /* plain let still works */
  /* do */
  expect_int (env, "(car (do ((i 0 (+ i 1)) (acc nil (cons i acc))) ((= i 3) acc)))", 2);
  expect_int (env, "(length (do ((i 0 (+ i 1)) (acc nil (cons i acc))) ((= i 3) acc)))", 3);
  expect_unspec(env, "(do ((i 0 (+ i 1))) ((= i 3)))");      /* no result forms */
  expect_int (env, "(do ((i 0 (+ i 1)) (k 10)) ((= i 3) k))", 10);  /* no step */
  run(env, "(define cnt 0)");
  expect_int (env, "(do ((i 0 (+ i 1))) ((= i 4) cnt) (set! cnt (+ cnt i)))", 6);
  expect_sym (env, "(do ((i 3000 (- i 1))) ((= i 0) 'ok))", "ok");  /* tail */
  run(env, "(define loop 'mine)");
  expect_sym (env, "(do ((i 0 (+ i 1))) ((= i 2) loop))", "mine");  /* gensym name */
  run(env, "(define (do-in-fn n) (do ((i 0 (+ i 1)) (s 0 (+ s i))) ((= i n) s)))");
  expect_int (env, "(do-in-fn 5)", 10);                      /* displaced site */
  expect_int (env, "(do-in-fn 6)", 15);
  /* user-defined function still works alongside prelude */
  run(env, "(define sq (lambda (x) (* x x)))");
  expect_int (env, "(sq 9)", 81);
  expect_int (env, "(foldl + 0 (map sq '(1 2 3)))", 14);

  printf("\n%s (%d failure%s)\n",
         failures ? "FAILURES" : "ALL PASS",
         failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
