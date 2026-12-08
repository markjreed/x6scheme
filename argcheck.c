/* No recursion in this file: static locals avoid cc65's slow software-stack
   addressing. (Do not add recursive functions here.) */
#pragma static-locals(on)
#include "argcheck.h"
#include "eval.h"
#include "fp.h"
#include "lists.h"
#include "types.h"

/* Does 'node' satisfy spec type char 't'? 'a' = any. */
int spec_type_ok(node_t *node, char t) {
  switch (t) {
  case 'i': return node->type == nt_integer;
  case 'u': return node->type == nt_integer;
  case 'n': return node->type == nt_integer || node->type == nt_float;
  case 's': return node->type == nt_symbol;
  case 'p': return node->type == nt_pair || node->type == nt_nil;
  case 'a': return 1;
  default:  return 1;
  }
}

/* A wrong argument count is reported in preference to a wrong type: (car 1 2)
   is "Wrong number of arguments", not "Wrong argument type". So a type
   mismatch is only noted while walking the list, and reported at the end if
   the count turned out to be right. */
/* et_ok if the argument in this list cell satisfies t, else the error.
   For 'i' and 'u' a float with a whole value in range is accepted, and
   replaced by the integer; a whole float out of range is et_range. */
static char cell_ok(node_t *cell, char t) {
  if (spec_type_ok(car(cell), t))
    return et_ok;
  if ((t == 'i' || t == 'u') && car(cell)->type == nt_float)
    return fp_coerce_int(cell, t == 'u');
  return et_type;
}
int check_args(node_t *args, const char *spec) {
  const char *s = spec;
  char t, e;
  char bad = et_ok;           /* the first type or range error found */
  while (*s) {
    if (*s == '?') {
      /* Optional single argument of the following type. */
      t = *++s;
      if (!t)
        break;              /* malformed spec; treat as done */
      ++s;
      if (nilp(args))
        goto done;          /* absent is fine */
      if ((e = cell_ok(args, t)) && !bad)
        bad = e;
      args = cdr(args);
      /* After an optional arg, nothing more is required; but allow the
         spec to continue describing further optionals. */
      continue;
    }
    if (*s == '*') {
      /* Variadic rest: zero or more of the following type. */
      t = *++s;
      if (!t)
        break;
      ++s;
      while (!nilp(args)) {
        if ((e = cell_ok(args, t)) && !bad)
          bad = e;
        args = cdr(args);
      }
      /* '*' consumes everything; anything after it in the spec is ignored. */
      goto done;
    }
    /* Required argument of type *s. */
    t = *s++;
    if (nilp(args)) {
      _eval_error = et_arity;
      return 0;
    }
    if ((e = cell_ok(args, t)) && !bad)
      bad = e;
    args = cdr(args);
  }
  /* Spec exhausted: any leftover args are an arity error. */
  if (!nilp(args)) {
    _eval_error = et_arity;
    return 0;
  }
done:
  if (bad) {
    _eval_error = bad;
    return 0;
  }
  return 1;
}
