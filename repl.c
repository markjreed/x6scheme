#include "builtins.h"
#include "chomp.h"
#include "environment.h"
#include "eval.h"
#include "heap.h"
#include "page.h"
#include "nonstdio.h"
#include "prelude.h"
#include "read.h"
#include "symbol.h"
#include "types.h"
#ifdef DEBUG
#include <stdio.h>
#endif
#include <string.h>

/* Total input buffer for one REPL entry, continuation lines included:
   about three full 80-column lines. Longer code belongs in a file (load).
   At most 256, the most getline can fill (it counts in a byte). A form
   that doesn't fit is reported as "Input too long". */
#define INPUT_BUF_SIZE 256

/* The input buffer is static, not a local: it would take an eighth of the
   2K C stack that eval() recurses on. Large auto arrays misbehave under
   some cc65 builds with -O. Lines are read straight into it (there used to
   be a separate 81-byte first-line buffer). */
int main() {
  static char buffer[INPUT_BUF_SIZE];
  char *tail;       /* points to end of current content for appending */
  node_t *result = (node_t *)0;
  node_t *expr;
  node_t *env;
  uint16_t start;   /* buffer offset where the form being read begins */
  char too_long;    /* the entry didn't fit in buffer */

  /* Clear the KERNAL status byte before the first read. LOAD leaves ST with
     the EOF bit set, and chrin() treats that as end of input after every
     character. This used to happen by accident: cc65's stdio startup code
     (pulled in by an assert and debug.c) cleared it. */
  init_io();
  page_init();        /* find the RAM banks for paged-out code and symbol names */
  env = make_env(nil);

  (void)builtin_banner(nil);
  load_builtins(env);
  eval_init();
  gc_set_base(env);   /* global env is always a GC root (for emergency gc) */

  /* Load the baked-in library. A failure here is a build-time bug in
     prelude.scm, so report it clearly and stop rather than run with a
     partially-loaded library. */
  if (run_prelude(env) != et_ok) {
    putln("FATAL: prelude failed to load");
    return 1;
  }

  /* Collect the transient garbage produced while evaluating the prelude
     before accepting user input. Otherwise the FIRST user expression runs
     against a nearly-full heap (the loop's gc only runs AFTER each
     iteration), which can panic unless the user happens to run a trivial
     expression like (free) first. */
  gc_seal_request();   /* the prelude becomes permanent */
  gc(env);

  for (;; gc(env)) {
    /* --- Read first line --- */
    chrout('>');
    chrout(' ');
    if (!getline(buffer, sizeof(buffer)))
      break;
    too_long = getline_too_long;
    chomp(buffer);
    /* Strip leading '>' (paste-back mode) */
    if (buffer[0] == '>')
      memmove(buffer, buffer + 1, strlen(buffer));

    init_parser(buffer);

    /* --- Read + continue loop --- */
    for (;;) {
      if (too_long)
        break;           /* don't evaluate a line that was cut off */
      start = parser_pos();
      expr = read_node();
      if (parse_error() == et_incomplete) {
        /* Expression isn't finished — prompt for and append another line,
           then re-parse from the start of the unfinished form. Forms
           before it on the line have already been evaluated, so drop them
           first (as load does); otherwise re-parsing the whole buffer
           would evaluate them again. The parser doesn't resume a half-read
           list in place, so restarting the form is the robust way to
           complete it. */
        memmove(buffer, buffer + start, strlen(buffer + start) + 1);
        tail = buffer + strlen(buffer);
        if (too_long || tail >= buffer + INPUT_BUF_SIZE - 2) {
          too_long = 1;    /* no room for another line */
          break;
        }
        *tail++ = '\n';    /* separates tokens and ends any ; comment */
        *tail   = '\0';
        fresh_line();      /* after any output from forms already run */
        putstr(".. ");
        if (!getline(tail, (int)(buffer + INPUT_BUF_SIZE - tail)))
          break;
        if (getline_too_long) {
          too_long = 1;
          break;
        }
        chomp(tail);
        init_parser(buffer);   /* re-parse the full accumulated expression */
        continue;
      }

      if (!expr)
        break;  /* et_ok + NULL = end of input on this buffer */

#ifdef DEBUG
      print_node(expr);
#endif
      /* The parsed form is reachable from nothing else; root it so a
         mid-expression GC can't free its not-yet-evaluated parts. */
      gc_push_root(expr);
      result = eval(expr, env);
      gc_pop_root();
      if (!result)
        break;
    }

    /* --- Error reporting --- */
    if (too_long) {
      fresh_line();
      putln("Input too long");   /* the unfinished form is dropped */
      continue;
    }
    /* If the expression printed something (display, write-char), put the
       result or error message on its own line. */
    fresh_line();

    /* A reader error (bad syntax, a number out of range) takes precedence:
       nothing after it on the line was evaluated. */
    switch (parse_error() != et_ok ? parse_error() : eval_error()) {
    case et_ok:
      if (result) {
        if (result != unspecified)   /* (display ...), (void ...): no echo */
          print_node(result);
        result = NULL;
      }
      continue;
    case et_syntax:
      putln("Syntax error");
      break;
    case et_arity:
      putln("Wrong number of arguments");
      break;
    case et_type:
      putln("Wrong argument type");
      break;
    case et_undefined:
      putstr("Undefined symbol: ");
      print_node(undefined_symbol());
      break;
    case et_range:
      putln("Value out of range");
      break;
    case et_depth:
      putln("Recursion too deep");
      break;
    case et_io:
      putln("File error");
      break;
    }
  }
  return 0;
}
