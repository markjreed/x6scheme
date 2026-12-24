/*
 * Regression test for GC rooting of the active call-frame chain.
 *
 * A multi-form lambda body whose first form makes a deeply-allocating,
 * lexically-unrelated call (e.g. callsys -> args! -> arg! recursion) must
 * not have ITS OWN frame swept during that call. Because of lexical
 * scoping the callee's frame does not chain back to the caller's, so the
 * caller frame is only kept alive by eval()'s per-invocation env root.
 * This reproduces the (rect ...) / (callsys ...) crash.
 *
 * Uses the real prelude so the actual args!/arg!/callsys definitions run.
 */
#include "argcheck.h"
#include "environment.h"
#include "eval.h"
#include "heap.h"
#include "lists.h"
#include "prelude.h"
#include "read.h"
#include "symbol.h"
#include "types.h"
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

void chrout(unsigned char c){putchar(c);}
void putstr(char*s){fputs(s,stdout);}
void putln(char*s){fputs(s,stdout);putchar('\n');}
void putint(int v) { printf("%d", v); }
void debug_printf(char*f,...){(void)f;}
void debug_putc(char c){(void)c;}
void debug_puts(char*s){(void)s;}
void dump_ast(node_t*n,char l){(void)n;(void)l;}
void panic(char*m){fprintf(stderr,"PANIC: %s\n",m);exit(2);}
node_t *true;

static node_t*b_add(node_t*a){if(!check_args(a,"*i"))return NULL;integer_t r=0;node_t*p;for(p=a;!nilp(p);p=cdr(p))r+=car(p)->value.integer;return make_integer_node(r);}
static node_t*b_mul(node_t*a){if(!check_args(a,"*i"))return NULL;integer_t r=1;node_t*p;for(p=a;!nilp(p);p=cdr(p))r*=car(p)->value.integer;return make_integer_node(r);}
static node_t*b_sub(node_t*a){if(!check_args(a,"i*i"))return NULL;integer_t r;node_t*p;if(nilp(cdr(a))){r=0;p=a;}else{r=car(a)->value.integer;p=cdr(a);}for(;!nilp(p);p=cdr(p))r-=car(p)->value.integer;return make_integer_node(r);}
static node_t*b_car(node_t*a){if(!check_args(a,"p"))return NULL;return nilp(car(a))?nil:caar(a);}
static node_t*b_cdr(node_t*a){if(!check_args(a,"p"))return NULL;return nilp(car(a))?nil:cdr(car(a));}
static node_t*b_cons(node_t*a){if(!check_args(a,"a?a"))return NULL;return nilp(cdr(a))?cons(car(a),nil):cons(car(a),cadr(a));}
static node_t*b_list(node_t*a){return a;}
static node_t*b_nilp(node_t*a){if(!check_args(a,"a"))return NULL;return nilp(car(a))?true:nil;}
static node_t*b_eq(node_t*a){if(!check_args(a,"*i"))return NULL;return(car(a)->value.integer==cadr(a)->value.integer)?true:nil;}
static node_t*b_free(node_t*a){(void)a;return make_integer_node(13500);}
static node_t*b_pokew(node_t*a){if(!check_args(a,"ii"))return NULL;return make_integer_node(0);}
static node_t*b_sys(node_t*a){if(!check_args(a,"i*i"))return NULL;return nil;}

static node_t *b_gensym(node_t *a){(void)a;return symbol_node(gensym());}
void load_builtins(node_t*env){
  make_binding(env,make_symbol_node("nil"),nil);
  true = make_symbol_node("#t"); gc_push_root(true);  /* root across the next allocation */
  make_binding(env, make_symbol_node("true"), true); gc_pop_root();
  intern_builtin("+",b_add);intern_builtin("-",b_sub);intern_builtin("*",b_mul);
  intern_builtin("car",b_car);intern_builtin("cdr",b_cdr);intern_builtin("cons",b_cons);
  intern_builtin("list",b_list);intern_builtin("null?",b_nilp);intern_builtin("=",b_eq);
  intern_builtin("pokew",b_pokew);intern_builtin("peekw",b_pokew);
  intern_builtin("sys",b_sys);intern_builtin("free",b_free);
  intern_builtin("gensym",b_gensym);   /* the prelude makes do's loop name */
  intern_builtin("reverse",builtin_reverse);intern_builtin("append",builtin_append);
}

static int failures = 0;
static node_t *g_env;
static node_t *run(const char *src){
  node_t *e,*r=nil; init_parser((char*)src);
  while((e=read_node())){ gc_push_root(e); r=eval(e,g_env); gc_pop_root(); if(!r) return NULL; }
  return (parse_error()==et_ok)?r:NULL;
}
static void ok_call(const char *src){
  node_t *r;
  gc(g_env);
  r = run(src);
  if (!r) { printf("FAIL %-32s -> error %d\n", src, (int)eval_error()); failures++; }
  else    { printf("ok   %-32s\n", src); }
}

int main(void){
  g_env=make_env(nil); gc_set_base(g_env); load_builtins(g_env); eval_init();
  if(run_prelude(g_env)!=et_ok){printf("prelude load failed\n");return 1;}
  gc_seal_request();   /* as the REPL does */
  gc(g_env);

  /* Reproduce the original crash shape WITHOUT the (now-C) graphics
     builtins: a multi-form lambda body whose FIRST form deeply recurses
     into a lexically-unrelated helper (so the helper's frames don't chain
     back to the caller's frame). If the caller frame isn't rooted during
     that recursion, an emergency GC frees it and the SECOND body form
     crashes reading the (now-freed) parameters. */
  run("(define burn (lambda (n) (if (= n 0) nil (cons n (burn (- n 1))))))");
  /* churn repeats a moderately deep burn from a tail loop: same heap churn
     as one very deep recursion, but within the interpreter's depth limit
     (eval refuses to nest past what the X16's stacks allow, ~28 levels of
     non-tail recursion; this test used to call (burn 60)). */
  run("(define churn (lambda (k) (if (= k 0) nil (begin (burn 20) (churn (- k 1))))))");
  /* outer has 6 params; first body form burns heap via churn, second form
     reads all six params back — mirrors the old callsys structure. */
  run("(define outer (lambda (a b c d e f)"
      "  (churn 6)"                /* lexically-unrelated, heap-heavy calls */
      "  (+ a b c d e f)))");      /* must still see params a..f */

  { int i; char ok=1;
    for (i=0;i<40;i++) {
      node_t *r;
      gc(g_env);
      r = run("(outer 1 2 3 4 5 6)");
      if (!r || r->type!=nt_integer || r->value.integer!=21) {
        printf("FAIL iteration %d: ", i);
        if (r) print_node(r); else printf("error %d\n",(int)eval_error());
        failures++; ok=0; break;
      }
    }
    if (ok) printf("ok   (outer ...) x40: caller frame survived deep callee recursion\n");
  }

  printf("\n%s (%d failure%s)\n", failures?"FAILURES":"ALL PASS",
         failures, failures==1?"":"s");
  return failures ? 1 : 0;
}
