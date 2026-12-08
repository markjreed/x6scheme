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
/* The argument in this list cell satisfies t. For 'i' and 'u' a float
   with a whole value in range is accepted, and replaced by the integer. */
static char cell_ok(node_t *cell, char t) {
  return spec_type_ok(car(cell), t) ||
         ((t == 'i' || t == 'u') && fp_coerce_int(cell, t == 'u'));
}
int check_args(node_t *args, const char *spec) {
  const char *s = spec;
  char t;
  char bad_type = 0;
  while (*s) {
    if (*s == '?') {
      /* Optional single argument of the following type. */
      t = *++s;
      if (!t)
        break;              /* malformed spec; treat as done */
      ++s;
      if (nilp(args))
        goto done;          /* absent is fine */
      if (!cell_ok(args, t))
        bad_type = 1;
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
        if (!cell_ok(args, t))
          bad_type = 1;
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
    if (!cell_ok(args, t))
      bad_type = 1;
    args = cdr(args);
  }
  /* Spec exhausted: any leftover args are an arity error. */
  if (!nilp(args)) {
    _eval_error = et_arity;
    return 0;
  }
done:
  if (bad_type) {
    _eval_error = et_type;
    return 0;
  }
  return 1;
}
