#include "debug.h"
#include "environment.h"
#include "eval.h"
#include "heap.h"
#include "lists.h"
#include "nonstdio.h"
#include "page.h"
#include "symbol.h"
#include "types.h"
#include <stdint.h>
#ifdef DEBUG
#include <stdio.h>
#endif
#include <stdlib.h>
#include <string.h>

error_t _eval_error;
node_t *_undefined_symbol;

/* Pre-interned special-form symbols for fast pointer-comparison dispatch. */
static symbol_t *sym_quote;
static symbol_t *sym_define;
static symbol_t *sym_set;
static symbol_t *sym_lambda;
static symbol_t *sym_if;
static symbol_t *sym_begin;
static symbol_t *sym_defmacro;
static symbol_t *sym_quasiquote;
static symbol_t *sym_unquote;
static symbol_t *sym_unquote_splicing;
static symbol_t *sym_and;
static symbol_t *sym_or;
static symbol_t *sym_cond;
static symbol_t *sym_else;

/* Intern the name of a form eval_inner dispatches on, and tag it so an
   ordinary call can skip all the special-form comparisons with one bit
   test. (unquote, unquote-splicing and else are only meaningful inside
   other forms, so they are interned without the tag.) */
static symbol_t *special(const char *name) {
  symbol_t *s = intern(name);
  sym_flags(s) |= SYM_SPECIAL;
  return s;
}
/* Fast-path operators (sym_op): (OP a b) with two integer arguments is
   computed in eval without building an argument list. The names, in the
   order of their codes 1-7. */
#define OP_ADD 1
#define OP_SUB 2
#define OP_LT  3                 /* 3-7: comparisons, see cmp_ok */
static const char fast_ops[] = "+\0-\0<\0>\0=\0<=\0>=\0";
/* For each comparison code, the outcomes it accepts: 1 = less, 2 = equal,
   4 = greater. */
static const unsigned char cmp_ok[8] = { 0, 0, 0, 1, 4, 2, 3, 6 };
void eval_init(void) {
  sym_quote  = special("quote");
  sym_define = special("define");
  sym_set    = special("set!");
  sym_lambda = special("lambda");
  sym_if     = special("if");
  sym_begin  = special("begin");
  sym_defmacro = special("defmacro");
  sym_quasiquote       = special("quasiquote");
  sym_unquote          = intern("unquote");
  sym_unquote_splicing = intern("unquote-splicing");
  sym_and  = special("and");
  sym_or   = special("or");
  sym_cond = special("cond");
  sym_else = intern("else");
  {
    const char *name = fast_ops;
    unsigned char op;
    for (op = 1; op <= 7; ++op, name += strlen(name) + 1)
      sym_flags(intern(name)) |= op << SYM_OP_SHIFT;
  }
}

error_t eval_error() { return _eval_error; }

node_t *undefined_symbol() { return _undefined_symbol; }

/* Hot path: inline more (what -Oi does for the whole file). eval.c is
   compiled with -O; only these functions get the larger code size. */
#pragma codesize(push, 200)
/*
 * Evaluate a non-pair expression (symbol lookup or self-evaluating atom)
 * without the cost of the full eval() wrapper (root pushes etc.). Callers
 * must already have env protected as a GC root. Returns NULL with
 * _eval_error set if the symbol is undefined.
 */
static node_t *eval_atom(node_t *expr, node_t *env) {
  node_t *result;
  symbol_t *s;

  _eval_error = et_ok;
  if (expr->type != nt_symbol)
    return expr;  /* integer, builtin, closure, nil: self-evaluating */

  s = sym_of(expr);
  /* A symbol never passed to make_binding cannot be in any environment. */
  if (sym_bound(s)) {
    result = lookup(env, expr);
    if (result)
      return result;
  }
  /* Builtin used as a first-class value (e.g. (apply + '(1 2))):
     materialize a builtin node on demand. */
  if (sym_builtin(s))
    return make_builtin_node(sym_builtin(s));
  /* Report via _eval_error/_undefined_symbol; the REPL prints the message
     (no printing here: eval also runs during prelude load and builtins). */
  _eval_error = et_undefined;
  _undefined_symbol = expr;
  return NULL;
}

/* Evaluate x in env, skipping the eval() wrapper for atoms. */
#define EVAL(x, env) \
  ((x)->type == nt_pair ? eval((x), (env)) : eval_atom((x), (env)))

/* Call a builtin's C function. The evaluated argument list is not reachable
   from the global env, so protect it as a GC root while the builtin runs
   (builtins allocate result nodes and may trigger an emergency GC). */
static node_t *call_fn(function_t fn, node_t *args) {
  node_t *r;
  gc_push_root(args);
  r = fn(args);
  gc_pop_root();
  return r;
}

/* apply a builtin directly — no TCO needed, it's a C call */
static node_t *apply_builtin(node_t *fn, node_t *args) {
  return call_fn(fn->value.function, args);
}

/*
 * Evaluate each element of an argument list, returning a NEW list of the
 * results.  We must NOT evaluate in place: the argument list is part of a
 * stored expression (e.g. a lambda body) that is reused on every call, so
 * overwriting its cars would corrupt the program (replacing parameter
 * symbols with the values from the first call).
 *
 * Returns the fresh list, or NULL with _eval_error set on failure.
 * A nil argument list yields nil.
 */
static node_t *eval_args(node_t *args, node_t *env) {
  node_t *head, *tail, *val, *cell;

  if (nilp(args))
    return nil;

  head = nil;
  tail = nil;
  /* Protect, across the inner eval() calls (which may allocate heavily and
     trigger an emergency GC): the source arg list + caller's env, and the
     partial result list we're building. We re-point the second root to the
     growing 'head' each iteration via pop/push. */
  gc_push_root(args);
  gc_push_root(env);
  gc_push_root(head);          /* slot that tracks the partial result */
  while (!nilp(args)) {
    if (args->type != nt_pair) {   /* improper argument list */
      gc_pop_root(); gc_pop_root(); gc_pop_root();
      _eval_error = et_syntax;
      return NULL;
    }
    gc_pop_root();             /* drop stale head */
    gc_push_root(head);        /* protect current head during eval */
    val = EVAL(car(args), env);
    if (!val) {
      gc_pop_root(); gc_pop_root(); gc_pop_root();
      return NULL;
    }
    gc_push_root(val);         /* protect val across the cons allocation */
    cell = cons(val, nil);
    gc_pop_root();
    if (nilp(head))
      head = cell;
    else
      cdr(tail) = cell;
    tail = cell;
    args = cdr(args);
  }
  gc_pop_root(); gc_pop_root(); gc_pop_root();
  return head;
}

/*
 * eval — iterative via goto for tail-call optimization.
 *
 * Any recursive call that is in tail position is replaced with:
 *   expr = <new-expr>; env = <new-env>; goto top;
 *
 * This covers:
 *   - both branches of (if ...)
 *   - all but the last expression in a lambda body (non-tail, still recurse)
 *   - the last expression in a lambda body (tail, loop back)
 *   - a direct closure call whose operator is already resolved
 */
static node_t *eval_inner(node_t *expr, node_t *env);

#ifdef __CC65__
/* Linker symbols from the cx16 config: the C stack occupies
   [__HIMEM__ - __STACKSIZE__, __HIMEM__) and grows down. (cc65 prefixes C
   names with an underscore, so _HIMEM__ here is __HIMEM__ to the linker.)
   eval() stops once less than C_STACK_MARGIN bytes are left, which covers
   one more level of eval plus the deepest builtin call. */
extern char _HIMEM__[], _STACKSIZE__[];
#define C_STACK_MARGIN 384   /* page_in rebuilds a body by recursion too */
#define C_STACK_LIMIT ((unsigned int)_HIMEM__ - (unsigned int)_STACKSIZE__ \
                       + C_STACK_MARGIN)
/* The 6502 hardware stack ($0100-$01FF) holds every return address and
   wraps around silently when full. Each nested eval costs several JSRs, so
   it fills after roughly 30 levels of non-tail recursion, before the C
   stack does. Stop while at least HW_STACK_MIN bytes remain, enough for one
   more level, a builtin call, and the KERNAL's interrupt handler. */
#define HW_STACK_MIN 0x40
static unsigned char hw_sp;   /* scratch for tsx; inline asm needs a static */
#endif

/* The same limits as eval's own check below, for other recursive code (the
   reader): nonzero when the hardware stack, the C stack or the GC root
   stack is nearly full. (eval keeps its inline copy: it is the hot path.)
   This function's local sits a little below its caller's, so the C stack
   test is slightly conservative. */
char stack_low(void) {
#ifdef __CC65__
  unsigned char here;
  __asm__("tsx");
  __asm__("stx %v", hw_sp);
  if (hw_sp < HW_STACK_MIN || (unsigned int)&here < C_STACK_LIMIT)
    return 1;
#endif
  return gc_root_mark() > MAX_GC_ROOTS - EVAL_ROOT_HEADROOM;
}
/*
 * Public eval: wraps eval_inner so the active environment is protected as a
 * GC root for the whole call. eval is reentrant (it recurses for non-tail
 * subexpressions), and because of lexical scoping a callee's frame does NOT
 * chain back to its caller's frame — so protecting only the innermost
 * frame (a single slot) would let a caller's frame be swept during a
 * deeply-allocating callee. We therefore PUSH each active env onto the root
 * stack, so the entire chain of in-flight call frames stays rooted.
 *
 * We still keep gc_cur_env pointing at the innermost env (updated here and
 * at eval_inner's tail-call loop) as a convenience, but the push is what
 * actually protects the whole chain.
 */
node_t *eval(node_t *expr, node_t *env) {
  node_t *prev;
  node_t *r;
  unsigned char mark = gc_root_mark();
  /* Refuse to recurse further before the GC root stack or the C stack runs
     out. Either would be silent corruption: an unrooted live node gets
     swept, or the C stack (which cc65 never checks) grows down into the C
     heap, or the 6502 hardware stack wraps. Locals here live on the C
     stack, so &r measures its depth. */
#ifdef __CC65__
  __asm__("tsx");
  __asm__("stx %v", hw_sp);
#endif
  if (mark > MAX_GC_ROOTS - EVAL_ROOT_HEADROOM
#ifdef __CC65__
      || hw_sp < HW_STACK_MIN
      || (unsigned int)&r < C_STACK_LIMIT
#endif
      ) {
    _eval_error = et_depth;
    return NULL;
  }
  gc_push_root(env);
  prev = gc_set_cur_env(env);
  r = eval_inner(expr, env);
  gc_set_cur_env(prev);
  /* Reset rather than pop: eval_inner may have left a macro-expansion root
     on the stack (see the macro branch), and early error returns skip it. */
  gc_root_reset(mark);
  return r;
}
/*
 * Expand a macro call: bind the macro's formals to the UNEVALUATED argument
 * forms and evaluate its body in a fresh frame. The value of the last body
 * form is the expansion; the caller must root it before allocating.
 * Returns NULL with _eval_error set on failure.
 */
/*
 * Bind a closure's or macro's formals to args in the new frame env.
 * formals may be a proper list (a b c), a dotted list (a b . rest), or a
 * bare symbol (args): a symbol in tail position is bound to the list of
 * remaining arguments, possibly nil. Returns et_ok, et_arity (too few or
 * too many arguments) or et_syntax (a formals list containing a non-symbol
 * in tail position, e.g. (a . 5)).
 *
 * The caller must keep args and env rooted; the rest list is a tail of
 * args, and make_binding roots its own allocations.
 */
static error_t bind_formals(node_t *env, node_t *formals, node_t *args) {
  for (; formals->type == nt_pair; formals = cdr(formals)) {
    if (args->type != nt_pair)       /* nil, or an improper macro call */
      return et_arity;
    make_binding(env, car(formals), car(args));
    args = cdr(args);
  }
  if (formals->type == nt_symbol) {  /* rest parameter */
    make_binding(env, formals, args);
    return et_ok;
  }
  if (!nilp(formals))
    return et_syntax;
  return nilp(args) ? et_ok : et_arity;
}

#pragma codesize(pop)
static node_t *expand_macro(node_t *mac, node_t *args, node_t *env) {
  node_t *menv, *body, *result;
  unsigned char mark = gc_root_mark();
  /* The caller's frame is not reachable from the macro's frame (lexical
     scoping), and gc_cur_env is about to point at the macro's frame, so
     root the caller's env explicitly for the whole expansion. */
  gc_push_root(env);
  gc_push_root(args);
  menv = make_env(car(mac));
  gc_push_root(menv);
  _eval_error = bind_formals(menv, cadr(mac), args);
  if (_eval_error) {
    gc_root_reset(mark);
    return NULL;
  }
  gc_pop_root(); gc_pop_root();      /* menv, args (menv now via cur_env) */
  /* menv is reachable only through the current-env root while the body runs. */
  gc_set_cur_env(menv);
  result = nil;
  body = cddr(mac);
  if (body->type == nt_paged) {      /* rebuild the paged-out body */
    body = page_in(body);
    if (page_caller_roots)
      gc_push_root(body);            /* not in the resident table: keep it */
  }
  for (; !nilp(body); body = cdr(body)) {
    result = EVAL(car(body), menv);
    if (!result)
      break;
    gc_set_cur_env(menv);
  }
  gc_root_reset(mark);               /* caller env (and the body, if rooted) */
  return result;
}
/* True if x is a 2-element list headed by the symbol s, e.g. (unquote e). */
static char tagged(node_t *x, symbol_t *s) {
  return x->type == nt_pair && car(x) == symbol_node(s);
}

/*
 * Expand a quasiquote template. Atoms are returned as-is. (unquote e)
 * evaluates e. In a list, (unquote-splicing e) evaluates e and splices its
 * elements in; (a . (unquote e)) — i.e. `(a . ,e) — evaluates the tail.
 *
 * Unchanged structure is SHARED with the template rather than copied: a
 * list is only rebuilt from the first element that actually changed. That
 * keeps literal-heavy macro templates cheap on the node heap. (Safe because
 * nothing can mutate a list in place.) Nested quasiquote is not tracked: an
 * inner `(... ,x) is evaluated at the outer level.
 *
 * Returns NULL with _eval_error set on failure.
 */
static node_t *qq_expand(node_t *t, node_t *env) {
  node_t *sentinel, *tail, *rest, *e, *v, *p;
  unsigned char mark;
  if (t->type != nt_pair)
    return t;
  if (tagged(t, sym_unquote)) {
    if (cdr(t)->type != nt_pair || !nilp(cddr(t))) {
      _eval_error = et_arity;
      return NULL;
    }
    return EVAL(cadr(t), env);
  }
  mark = gc_root_mark();
  gc_push_root(t);
  gc_push_root(env);
  /* The result is built on cdr(sentinel), so rooting the sentinel roots the
     whole partial result. It is allocated only when the first change is
     found; until then (sentinel == NULL) we share the template. Its root
     slot is reserved now, at a fixed index, so the push/pop pairs around
     individual values below stay balanced. */
  sentinel = tail = (node_t *)0;
  gc_push_root(nil);              /* slot mark+2: the sentinel */

/* Append val to the result list (val is rooted across the allocation). */
#define QQ_APPEND(val) do {                         \
    gc_push_root(val);                              \
    cdr(tail) = cons((val), nil);                   \
    gc_pop_root();                                  \
    tail = cdr(tail);                               \
  } while (0)
/* First change: start the result and copy the unchanged prefix [t, rest). */
#define QQ_COPY_PREFIX() do {                       \
    if (!sentinel) {                                \
      sentinel = tail = cons(nil, nil);             \
      gc_set_root(mark + 2, sentinel);              \
      for (p = t; p != rest; p = cdr(p))            \
        QQ_APPEND(car(p));                          \
    }                                               \
  } while (0)

  for (rest = t; rest->type == nt_pair; rest = cdr(rest)) {
    if (rest != t && tagged(rest, sym_unquote)) {
      /* dotted tail: `(a . ,e) reads as (a unquote e) */
      if (cdr(rest)->type != nt_pair || !nilp(cddr(rest))) {
        _eval_error = et_arity;
        goto fail;
      }
      v = EVAL(cadr(rest), env);
      if (!v) goto fail;
      gc_push_root(v);
      QQ_COPY_PREFIX();
      cdr(tail) = v;
      gc_root_reset(mark);
      return cdr(sentinel);
    }
    e = car(rest);
    if (tagged(e, sym_unquote_splicing)) {
      if (cdr(e)->type != nt_pair || !nilp(cddr(e))) {
        _eval_error = et_arity;
        goto fail;
      }
      v = EVAL(cadr(e), env);
      if (!v) goto fail;
      if (!listp(v)) {
        _eval_error = et_type;
        goto fail;
      }
      gc_push_root(v);
      QQ_COPY_PREFIX();
      if (nilp(cdr(rest))) {
        /* last element: share the spliced list instead of copying it */
        cdr(tail) = v;
        gc_root_reset(mark);
        return cdr(sentinel);
      }
      for (p = v; !nilp(p); p = cdr(p))
        QQ_APPEND(car(p));
      gc_pop_root();
      continue;
    }
    v = qq_expand(e, env);
    if (!v) goto fail;
    if (v != e || sentinel) {
      gc_push_root(v);
      QQ_COPY_PREFIX();
      QQ_APPEND(v);
      gc_pop_root();
    }
  }
  gc_root_reset(mark);
  if (!sentinel)
    return t;            /* nothing changed: share the template */
  cdr(tail) = rest;      /* nil, or an atom for a dotted template */
  return cdr(sentinel);
fail:
  gc_root_reset(mark);
  return NULL;
#undef QQ_APPEND
#undef QQ_COPY_PREFIX
}

/* Hot path: inline more (what -Oi does for the whole file). eval.c is
   compiled with -O; only these functions get the larger code size. */
/*
 * (OP a b) for a builtin tagged with sym_op (+ - < > = <= >=), not shadowed:
 * evaluate both arguments and, if they are integers and the result fits,
 * compute it here. That skips the argument list (two conses), the root
 * pushes around it, check_args and the general fold, which are most of the
 * cost of a simple arithmetic call. Anything else (a float, another type,
 * an overflow) builds the list and calls the builtin, so results and errors
 * are the same as without this path. Outside the codesize(200) regions:
 * inlined there it cost over 1 KB.
 */
static node_t *eval_fast_op(symbol_t *opsym, node_t *args, node_t *env) {
  node_t *a;
  /* Static: only used after the last recursive EVAL below. */
  static node_t *b;
  static integer_t x, w, z;
  static unsigned char op;
  if (!pairp(args) || !pairp(cdr(args)) || !nilp(cddr(args))) {
    args = eval_args(args, env);    /* not two arguments: the general way */
    if (!args && _eval_error) return NULL;
    return call_fn(sym_builtin(opsym), args);
  }
  a = EVAL(car(args), env);
  if (!a) return NULL;
  gc_push_root(a);
  b = EVAL(cadr(args), env);
  if (!b) return NULL;           /* eval() resets the root stack */
  if (a->type == nt_integer && b->type == nt_integer) {
    op = sym_op(opsym);
    x = a->value.integer;
    w = b->value.integer;
    if (op >= OP_LT) {
      gc_pop_root();
      return cmp_ok[op] & (x < w ? 1 : x == w ? 2 : 4) ? true : nil;
    }
    /* x - y is x + ~y + 1; one overflow test covers both: the operands
       have the same sign and the result's differs. */
    if (op == OP_SUB)
      w = ~w;
    z = (integer_t)(x + w + (op == OP_SUB));
    if (((x ^ z) & (w ^ z)) >= 0) {
      gc_pop_root();
      return make_integer_node(z);
    }
  }
  gc_push_root(b);
  args = cons(b, nil);
  gc_push_root(args);
  args = cons(a, args);
  gc_root_reset(gc_root_mark() - 3);
  return call_fn(sym_builtin(opsym), args);
}

/* eval_inner is compiled at cc65's default code-size setting, not the
   codesize(200) of the helpers above: about 1.3 KB smaller, a few percent
   slower (since v0.25.2, for room in main RAM; see TASKS.md). */
static node_t *eval_inner(node_t *expr, node_t *env) {
  /* All locals declared at top for C89 compliance (cc65). */
  node_t *op, *args, *result, *sym, *val;
  node_t *fn, *body;
  symbol_t *opsym;
  /* "keep" root: one GC-root slot per invocation, pushed on first use and
     then overwritten, holding whatever the code being run now lives in and
     that nothing else references: a macro expansion, or an anonymous
     closure (whose body we execute). Replacing it is safe because each
     replacement happens at a point where the previous owner is no longer
     needed (we've moved on to the expansion, or into the closure body). */
  char keep = 0;
  unsigned char keep_slot = 0;
#define KEEP(x) do {                                   \
    if (keep) gc_set_root(keep_slot, (x));             \
    else { keep_slot = gc_root_mark(); gc_push_root(x); keep = 1; } \
  } while (0)

top:
  /* On tail-call loops env may have changed; keep the GC root current. */
  gc_set_cur_env(env);
  _eval_error = et_ok;

#ifdef DEBUG
  printf("Into eval:");
  print_node(expr);
#endif

  /* --- self-evaluating and symbol lookup --- */
  if (expr->type != nt_pair)
    return eval_atom(expr, env);

  /* No up-front listp(expr) walk: improper argument lists are detected as
     they are traversed (eval_args, and the special-form checks below). */
  op   = car(expr);
  args = cdr(expr);

  /* --- compound operator, e.g. ((lambda (x) ...) 5): evaluate it --- */
  if (op->type == nt_pair) {
    op = eval(op, env);
    if (!op) return NULL;
  }
  /* --- already-resolved operator: a function value, not a name.
     Nothing else necessarily references it (an anonymous lambda, or a
     value spliced into a macro expansion), so it is rooted while its
     args are evaluated and, for a closure, while its body runs. --- */
  if (op->type == nt_builtin) {
    gc_push_root(op);
    args = eval_args(args, env);
    gc_pop_root();
    if (!args && _eval_error) return NULL;
    return apply_builtin(op, args);
  }
  if (op->type == nt_closure) {
    gc_push_root(op);
    args = eval_args(args, env);
    gc_pop_root();
    if (!args && _eval_error) return NULL;
    fn = op;
    KEEP(fn);
    goto apply_closure;
  }

  /* --- special forms and symbol-headed expressions --- */
  if (op->type != nt_symbol) {
    _eval_error = et_syntax;
    return NULL;
  }

  opsym = sym_of(op);
  /* Ordinary call: one bit test instead of comparing against every
     special-form name below. */
  if (!sym_special(opsym))
    goto named_call;
  if (opsym == sym_quote) {
    if (!listp(args) || nilp(args) || !nilp(cdr(args))) {
#ifdef DEBUG
      printf("arity error %s:%d", __FILE__, __LINE__);
#endif
      _eval_error = et_arity;
      return NULL;
    }
    return car(args);

  } else if (opsym == sym_define) {
    /* (define name value), or the function shorthand
       (define (name . formals) body...) = (define name (lambda formals body...)),
       which also allows rest parameters: (define (f a . rest) ...). */
    if (!listp(args) || nilp(args) || nilp(cdr(args))) {
      _eval_error = et_arity;
      return NULL;
    }
    sym = car(args);
    val = (node_t *)0;
    if (sym->type == nt_pair) {      /* function shorthand */
      val = make_closure_node(env, cdr(sym), cdr(args));
      sym = car(sym);
    } else if (!nilp(cddr(args))) {  /* (define name value) takes two */
      _eval_error = et_arity;
      return NULL;
    }
    if (sym->type != nt_symbol) {    /* checked before make_binding uses it */
      _eval_error = et_type;
      return NULL;
    }
    if (!val) {
      val = EVAL(cadr(args), env);
      if (!val) return NULL;
    }
    _eval_error = make_binding(env, sym, val);
    if (_eval_error) return NULL;
    return sym;

  } else if (opsym == sym_set) {
    if (!listp(args) || nilp(args) || nilp(cdr(args)) || !nilp(cdr(cdr(args)))) {
#ifdef DEBUG
      printf("arity error %s:%d", __FILE__, __LINE__);
#endif
      _eval_error = et_arity;
      return NULL;
    }
    sym = car(args);
    if (sym->type != nt_symbol) {
      _eval_error = et_type;
      return NULL;
    }
    result = lookup(env, sym);
    if (!result) {
      _eval_error = et_undefined;
      _undefined_symbol = sym;
      return NULL;
    }
    val = EVAL(cadr(args), env);
    if (!val) return NULL;
    _eval_error = set_binding(env, sym, val);
    if (_eval_error) {
      _undefined_symbol = sym;
      return NULL;
    }
    return result;

  } else if (opsym == sym_lambda) {
    if (!listp(args) || nilp(args) || nilp(cdr(args))) {
#ifdef DEBUG
      printf("arity error %s:%d", __FILE__, __LINE__);
#endif
      _eval_error = et_arity;
      return NULL;
    }
    return make_closure_node(env, car(args), cdr(args));

  } else if (opsym == sym_if) {
    /* (if test then [else]): check for 2 or 3 args without calling
       length(). Type-check each cell instead of walking with listp():
       improper tails fail the nt_pair test before any cdr() is taken. */
    if (args->type != nt_pair || cdr(args)->type != nt_pair ||
        (!nilp(cddr(args)) &&
         (cddr(args)->type != nt_pair || !nilp(cdr(cddr(args)))))) {
#ifdef DEBUG
      printf("arity error %s:%d", __FILE__, __LINE__);
#endif
      _eval_error = et_arity;
      return NULL;
    }
    /* Tail call: evaluate condition, then loop on the chosen branch. */
    result = EVAL(car(args), env);
    if (!result && _eval_error) return NULL;
    if (!nilp(result)) {
      expr = cadr(args);
    } else if (nilp(cddr(args))) {
      return unspecified;     /* false with no else part */
    } else {
      expr = caddr(args);
    }
    goto top;

  } else if (opsym == sym_begin) {
    /* (begin e1 e2 ... eN): evaluate each in order, return the last.
       (begin) with no forms yields nil. All but the last are non-tail;
       the last is a tail call (loop back to top) so begin is TCO-safe. */
  sequence:   /* also entered from cond, with args = the chosen clause's body */
    if (!listp(args)) {
      _eval_error = et_syntax;
      return NULL;
    }
    if (nilp(args))
      return nil;
    while (!nilp(cdr(args))) {
      result = EVAL(car(args), env);
      if (!result) return NULL;
      args = cdr(args);
    }
    expr = car(args);   /* last form: tail position */
    goto top;
  } else if (opsym == sym_and || opsym == sym_or) {
    /* (and e...) stops at the first false (nil) value and returns nil;
       (or e...) stops at the first true value and returns it. Otherwise
       both return the last value, which is evaluated as a tail call.
       (and) is #t, (or) is nil. */
    if (nilp(args))
      return opsym == sym_and ? true : nil;
    while (args->type == nt_pair && !nilp(cdr(args))) {
      result = eval(car(args), env);
      if (!result) return NULL;
      if (nilp(result) == (opsym == sym_and))
        return result;      /* and: nil; or: the first true value */
      args = cdr(args);
    }
    if (args->type != nt_pair) {   /* improper argument list */
      _eval_error = et_syntax;
      return NULL;
    }
    expr = car(args);   /* last form: tail position */
    goto top;
  } else if (opsym == sym_cond) {
    /* (cond (test body...) ... (else body...)): run the body of the first
       clause whose test is true, returning its last value (a tail call).
       A clause with no body, (test), returns the test's value. No match
       returns the unspecified value, like when. No => clauses. */
    for (; !nilp(args); args = cdr(args)) {
      if (args->type != nt_pair || car(args)->type != nt_pair) {
        _eval_error = et_syntax;
        return NULL;
      }
      body = car(args);              /* the clause */
      if (car(body) == symbol_node(sym_else)) {
        result = true;               /* else: always taken */
      } else {
        result = eval(car(body), env);
        if (!result) return NULL;
        if (nilp(result))
          continue;
      }
      if (nilp(cdr(body)))
        return result;               /* (test): the test's value */
      args = cdr(body);
      goto sequence;                 /* run the body like begin */
    }
    return unspecified;
  } else if (opsym == sym_quasiquote) {
    if (args->type != nt_pair || !nilp(cdr(args))) {
      _eval_error = et_arity;
      return NULL;
    }
    return qq_expand(car(args), env);
  } else if (opsym == sym_defmacro) {
    /* (defmacro name (formals...) body...) */
    if (args->type != nt_pair || cdr(args)->type != nt_pair ||
        cddr(args)->type != nt_pair) {
      _eval_error = et_arity;
      return NULL;
    }
    sym = car(args);
    if (sym->type != nt_symbol) {
      _eval_error = et_type;
      return NULL;
    }
    val = make_closure_node(env, cadr(args), cddr(args));
    val->type = nt_macro;
    gc_push_root(val);
    _eval_error = make_binding(env, sym, val);
    gc_pop_root();
    if (_eval_error) return NULL;
    return sym;
  } else {
  named_call:
    /* Named function call. Resolve the operator in this order:
         1. a binding in the environment (lets users shadow/define)
         2. the symbol's builtin function pointer (zero-heap builtins)
       then evaluate args into a fresh list and apply. */
    /* Skip the environment walk for symbols that were never bound
       (every builtin that hasn't been shadowed). */
    result = sym_bound(opsym) ? lookup(env, op) : (node_t *)0;
    if (result) {
      op = result;
    } else if (sym_builtin(opsym)) {
      /* Builtin not shadowed by an env binding: call it directly,
         no builtin node ever allocated. */
      if (sym_op(opsym))
        return eval_fast_op(opsym, args, env);
      args = eval_args(args, env);
      if (!args && _eval_error) return NULL;
      return call_fn(sym_builtin(opsym), args);
    } else {
      _eval_error = et_undefined;
      _undefined_symbol = op;
      return NULL;
    }

    if (op->type == nt_macro) {
      /* Expand with unevaluated args, then DISPLACE: overwrite this call
         form, in place in the code, with the expansion, and evaluate it in
         this env as a tail call. The next time this code runs it finds the
         expanded form, so each use site is expanded only once (as if
         macros were expanded at compile time). The call's own cons cell
         is reused, so whatever refers to it (a lambda body, an enclosing
         expression) sees the expansion. An atom expansion becomes
         (begin atom). Consequences: an expansion must depend only on the
         argument forms, and redefining a macro doesn't change code that
         has already run. */
      result = expand_macro(op, args, env);
      if (!result) return NULL;
      /* No extra root needed: from here on the expansion is part of the
         code, which whoever is running it already keeps alive. */
      if (result->type == nt_pair) {
        car(expr) = car(result);
        cdr(expr) = cdr(result);
      } else {
        gc_push_root(result);        /* rooted across the cons */
        cdr(expr) = cons(result, nil);
        gc_pop_root();
        car(expr) = symbol_node(sym_begin);
      }
      gc_wb(expr);                   /* expr may be permanent library code */
      goto top;
    }
    if (op->type == nt_builtin) {
      args = eval_args(args, env);
      if (!args && _eval_error) return NULL;
      return apply_builtin(op, args);
    }

    if (op->type != nt_closure) {
      _eval_error = et_type;
      return NULL;
    }

    args = eval_args(args, env);
    if (!args && _eval_error) return NULL;
    fn = op;
    goto apply_closure;
  }

  /*
   * apply_closure: bind formals to already-evaluated args, then
   * iterate through the body, looping back to top for the last form.
   * This is where lambda tail calls get their TCO.
   */
apply_closure:
  /* fn = closure node: (captured-env . (formals . body...)).
     Protect the evaluated args and the new frame across make_binding
     allocations (an emergency GC here must not reclaim them). */
  gc_push_root(args);
  env = make_env(car(fn));
  gc_push_root(env);
  _eval_error = bind_formals(env, cadr(fn), args);
  gc_pop_root(); gc_pop_root();
  if (_eval_error) {
#ifdef DEBUG
    printf("arity error %s:%d", __FILE__, __LINE__);
#endif
    return NULL;
  }
  /* The active frame is now this new env. Register it as the current-env
     GC root BEFORE evaluating the body: the non-tail forms below recurse
     into eval (which can trigger an emergency GC), and this frame — holding
     the parameter bindings — is reachable only through gc_cur_env. Without
     this, a GC during a non-final body form would sweep the frame and free
     the parameters out from under the still-running body. */
  gc_set_cur_env(env);
  /* Evaluate all but the last body form normally (non-tail). */
  body = cddr(fn);
  if (body->type == nt_paged) {      /* rebuild the paged-out body */
    body = page_in(body);
    if (page_caller_roots)
      KEEP(body);                    /* not in the resident table: keep it */
  }
  while (!nilp(cdr(body))) {
    result = EVAL(car(body), env);
    if (!result) return NULL;
    gc_set_cur_env(env);   /* restore after the recursive eval changed it */
    body = cdr(body);
  }
  /* Last body form: tail call — loop back to top (which re-sets cur_env). */
  expr = car(body);
  goto top;
}

#undef KEEP
/*
 * apply — kept for external callers (builtins.c uses it).
 * Internally eval uses apply_closure directly via goto.
 */
node_t *apply(node_t *fn, node_t *args) {
  node_t *env, *body, *result;
  unsigned char mark = gc_root_mark();

  if (fn->type != nt_builtin && fn->type != nt_closure) {
    _eval_error = et_type;
    return NULL;
  }
  if (fn->type == nt_builtin)
    return (fn->value.function)(args);

  /* For the external apply (e.g. builtin_apply), we still recurse into
     eval for the body — TCO inside eval handles any tail calls within. */
  gc_push_root(args);
  env = make_env(car(fn));
  gc_push_root(env);
  _eval_error = bind_formals(env, cadr(fn), args);
  gc_pop_root(); gc_pop_root();
  if (_eval_error)
    return NULL;
  result = nil;
  body = cddr(fn);
  if (body->type == nt_paged) {      /* rebuild the paged-out body */
    mark = gc_root_mark();
    body = page_in(body);
    if (page_caller_roots)
      gc_push_root(body);            /* not in the resident table: keep it */
  }
  for (; !nilp(body); body = cdr(body)) {
    result = eval(car(body), env);
    if (!result) break;
  }
  gc_root_reset(mark);
  return result;
}
