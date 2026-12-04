/* Host test: force heavy allocation within a SINGLE expression and verify
   the emergency GC in make_node keeps it alive instead of panicking. */
#include "argcheck.h"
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

void putint(int v) { printf("%d", v); }
void debug_printf(char*f,...){(void)f;}
void debug_putc(char c){(void)c;}
void debug_puts(char*s){(void)s;}
void dump_ast(node_t*n,char l){(void)n;(void)l;}
void panic(char*m){fprintf(stderr,"PANIC: %s\n",m);exit(2);}
void chrout(unsigned char c){putchar(c);}
void putstr(char*s){fputs(s,stdout);}
void putln(char*s){fputs(s,stdout);putchar('\n');}

node_t *true;
static node_t *b_add(node_t*a){node_t*r=make_integer_node(0),*p;for(p=a;!nilp(p);p=cdr(p))r->value.integer+=car(p)->value.integer;return r;}
static node_t *b_sub(node_t*a){node_t*r,*p;if(nilp(cdr(a))){r=make_integer_node(0);p=a;}else{r=make_integer_node(car(a)->value.integer);p=cdr(a);}for(;!nilp(p);p=cdr(p))r->value.integer-=car(p)->value.integer;return r;}
static node_t *b_cons(node_t*a){return nilp(cdr(a))?cons(car(a),nil):cons(car(a),cadr(a));}
static node_t *b_car(node_t*a){return nilp(car(a))?nil:caar(a);}
static node_t *b_cdr(node_t*a){return nilp(car(a))?nil:cdr(car(a));}
static node_t *b_nilp(node_t*a){return nilp(car(a))?true:nil;}
static node_t *b_eq(node_t*a){return car(a)->value.integer==cadr(a)->value.integer?true:nil;}
void load_builtins(node_t *env){
  make_binding(env,make_symbol_node("nil"),nil);
  true = make_symbol_node("#t"); gc_push_root(true);  /* root across the next allocation */
  make_binding(env, make_symbol_node("true"), true); gc_pop_root();
  intern_builtin("+",b_add); intern_builtin("-",b_sub);
  intern_builtin("cons",b_cons); intern_builtin("car",b_car);
  intern_builtin("cdr",b_cdr); intern_builtin("nil?",b_nilp);
  intern_builtin("=",b_eq);
}

static node_t *g_env;
static node_t *run(const char *src){
  node_t *e,*r=nil; init_parser((char*)src);
  while((e=read_node())){ gc_push_root(e); r=eval(e,g_env); gc_pop_root(); if(!r) return NULL; }
  return (parse_error()==et_ok)?r:NULL;
}

int main(void){
  g_env=make_env(nil); gc_set_base(g_env); load_builtins(g_env); eval_init();

  /* build an N-element list, no GC between -- this is ONE expression */
  run("(define build (lambda (n) (if (= n 0) nil (cons n (build (- n 1))))))");
  run("(define len (lambda (l) (if (nil? l) 0 (+ 1 (len (cdr l))))))");
  /* repeatedly build-and-measure within single expressions, discarding
     results so each build's garbage must be reclaimed mid-stream.
     This is the pattern that used to OOM. */
  run("(define churn (lambda (n reps) (if (= reps 0) 42 (begin (build n) (churn n (- reps 1))))))");

  gc(g_env);
  printf("heap before churn: %d blocks\n", blocks_available());

  /* churn: build a 40-element list 50 times inside ONE expression.
     Total transient allocation ~ 40*50*~3 = thousands of nodes, far more
     than the 1024-block heap. Only survivable with mid-expression GC. */
  node_t *r = run("(churn 40 50)");
  if (!r) { printf("FAIL: churn errored\n"); return 1; }
  if (r->type == nt_integer && r->value.integer == 42)
    printf("ok: churn survived heavy mid-expression allocation -> 42\n");
  else { printf("FAIL: churn wrong result\n"); return 1; }

  printf("heap after churn: %d blocks\n", blocks_available());
  printf("ALL PASS\n");
  return 0;
}
