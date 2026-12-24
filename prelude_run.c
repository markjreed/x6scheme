#include "prelude.h"
#include "eval.h"
#include "heap.h"
#include "read.h"
#include "lists.h"
#include "types.h"
#ifdef __CX16__
#include "symbol.h"   /* mem_reclaim */
#include <string.h>
/*
 * Reclaiming the prelude text. The source string is only needed while it is
 * being parsed, and the parser only moves forward: once read_node() returns,
 * every byte before the parse position is dead (the reader copies symbol
 * names, so nothing points into the text). We hand that consumed text to
 * the symbol allocator as we go (mem_reclaim), so it becomes room for
 * symbols, both the prelude's own and the user's. The peak load-time cost
 * is one form's worth of text, which lets the prelude grow without
 * starving symbol memory.
 *
 * This writes into the prelude array (it is in RAM; "const" is only a C
 * promise), so run_prelude() can be called once only.
 */
#define reclaim(upto) mem_reclaim((char *)prelude, (upto))
#endif

/*
 * Parse and evaluate every top-level form in the baked-in prelude string.
 *
 * This mirrors the REPL's inner read/eval loop, but without prompting or
 * printing: the prelude is trusted, build-time source. On cc65 the text is
 * returned to the C heap as it is consumed (see reclaim() above).
 *
 * On the first parse or eval error we stop and return that error — a prelude
 * failure is a bug in prelude.scm, and main() should report it and halt rather
 * than drop the user into a REPL with a half-loaded library.
 */
error_t run_prelude(node_t *env) {
  node_t *expr;
  node_t *result;
#ifdef __CX16__
  char *end = (char *)prelude + strlen(prelude) + 1;   /* include the NUL */
#endif

  init_parser((char *)prelude);

  for (;;) {
    expr = read_node();

    if (parse_error() != et_ok)
      return parse_error();   /* includes et_incomplete = unbalanced prelude */

    if (!expr) {
#ifdef __CX16__
      reclaim(end);           /* the rest of the text, through the NUL */
#endif
      return et_ok;           /* clean end of prelude */
    }

#ifdef __CX16__
    reclaim((char *)prelude + parser_pos());   /* text before pos is dead */
#endif

    gc_push_root(expr);       /* parsed form is otherwise unrooted */
    result = eval(expr, env);
    gc_pop_root();
    if (!result)
      return eval_error() ? eval_error() : et_ok;

    /* Collect each form's transient garbage before loading the next, so a
       long prelude can't exhaust the heap mid-load. Everything a (define ...)
       needs to keep is already reachable from env by now. Note: read_node
       walks a buffer of chars, not heap nodes, so collecting here does not
       disturb parsing — but the expr we just evaluated is dead, and so is
       all its intermediate garbage. */
    gc(env);
  }
}
