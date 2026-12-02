#include "prelude.h"
#include "eval.h"
#include "heap.h"
#include "read.h"
#include "lists.h"
#include "types.h"

/*
 * Parse and evaluate every top-level form in the baked-in prelude string.
 *
 * This mirrors the REPL's inner read/eval loop, but without prompting or
 * printing: the prelude is trusted, build-time source. The parser only
 * reads (never writes) its buffer, so casting away const on the literal is
 * safe here.
 *
 * On the first parse or eval error we stop and return that error — a prelude
 * failure is a bug in prelude.l, and main() should report it and halt rather
 * than drop the user into a REPL with a half-loaded library.
 */
error_t run_prelude(node_t *env) {
  node_t *expr;
  node_t *result;

  init_parser((char *)prelude);

  for (;;) {
    expr = read_node();

    if (parse_error() != et_ok)
      return parse_error();   /* includes et_incomplete = unbalanced prelude */

    if (!expr)
      return et_ok;           /* clean end of prelude */

    gc_push_root(expr);       /* parsed form is otherwise unrooted */
    result = eval(expr, env);
    gc_pop_root();
    if (!result)
      return eval_error() ? eval_error() : et_ok;

    /* Collect each form's transient garbage before loading the next, so a
       long prelude can't exhaust the heap mid-load. Everything a (def ...)
       needs to keep is already reachable from env by now. Note: read_node
       walks a buffer of chars, not heap nodes, so collecting here does not
       disturb parsing — but the expr we just evaluated is dead, and so is
       all its intermediate garbage. */
    gc(env);
  }
}
