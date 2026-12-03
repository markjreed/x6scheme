#include "builtins.h"
#include "chomp.h"
#include "environment.h"
#include "eval.h"
#include "heap.h"
#include "nonstdio.h"
#include "prelude.h"
#include "read.h"
#include "symbol.h"
#include "types.h"
#ifdef DEBUG
#include <stdio.h>
#endif
#include <string.h>

/* Total input buffer. Large enough for multi-line expressions.
   80 chars per line * up to 8 continuation lines = 640 + some slack. */
#define INPUT_BUF_SIZE 640

/* The line buffers are static, not locals: together they are ~720 bytes, which
   exceeds the 256-byte reach of cc65's (sp),y addressing and also eats a third
   of the 2K C stack that eval() recurses on. Large auto arrays misbehave under
   some cc65 builds with -O. */
int main() {
  static char buffer[INPUT_BUF_SIZE];
  char *tail;       /* points to end of current content for appending */
  static char linebuf[81]; /* scratch buffer for one line of input */
  node_t *result = (node_t *)0;
  node_t *expr;
  node_t *env;
  uint16_t start;   /* buffer offset where the form being read begins */

  /* Clear the KERNAL status byte before the first read. LOAD leaves ST with
     the EOF bit set, and chrin() treats that as end of input after every
     character. This used to happen by accident: cc65's stdio startup code
     (pulled in by an assert and debug.c) cleared it. */
  init_io();
  env = make_env(nil);

  (void)builtin_banner(nil);
  load_builtins(env);
  eval_init();
  gc_set_base(env);   /* global env is always a GC root (for emergency gc) */

  /* Load the baked-in library. A failure here is a build-time bug in
     prelude.l, so report it clearly and stop rather than run with a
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
  gc(env);

  for (;; gc(env)) {
    /* --- Read first line --- */
    chrout('>');
    chrout(' ');
    if (!getline(linebuf, sizeof(linebuf)))
      break;
    chomp(linebuf);

    /* Strip leading '>' (paste-back mode) */
    if (linebuf[0] == '>')
      strcpy(buffer, linebuf + 1);
    else
      strcpy(buffer, linebuf);

    init_parser(buffer);

    /* --- Read + continue loop --- */
    for (;;) {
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
        if (tail < buffer + INPUT_BUF_SIZE - 2) {
          *tail++ = '\n';  /* separates tokens and ends any ; comment */
          *tail   = '\0';
        }
        fresh_line();      /* after any output from forms already run */
        putstr(".. ");
        if (!getline(tail, (int)(buffer + INPUT_BUF_SIZE - tail)))
          break;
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
