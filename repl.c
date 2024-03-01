#include "builtins.h"
#include "chomp.h"
#include "environment.h"
#include "eval.h"
#include "heap.h"
#include "nonstdio.h"
#include "read.h"
#include "symbol.h"
#include "types.h"
//#ifdef DEBUG
#include <stdio.h>
//#endif

int main() {
  char buffer[81];
  node_t *result = (node_t *)0;
  node_t *expr;
  node_t *env = make_env(nil);

  (void)builtin_banner(nil);
  printf("before load_builtins(), %d blocks available\n", blocks_available());
  load_builtins(env);
  printf("after load_builtins(), %d blocks available\n", blocks_available());

  for (;; gc(env)) {
    chrout('>');
    chrout(' ');
    if (!getline(buffer, sizeof(buffer)))
      break;
    chomp(buffer);
#ifdef DEBUG
printf("line read: %s\n", buffer);
#endif
    if (buffer[0] == '>') {
      init_parser(buffer+1);
    } else {
      init_parser(buffer);
    }
    while (
#ifdef DEBUG
    printf("top of repl\n"),
#endif
           expr = read_node()) {
#ifdef DEBUG
      print_node(expr);
#endif
      result = eval(expr, env);
      if (!result)
        break;
    }
    if (parse_error() == et_syntax) {
      putln("Syntax error");
      continue;
    }
    switch (eval_error()) {
    case et_ok:
      if (result) {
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
      putstr("Undefined symbol:");
      print_node(undefined_symbol());
      break;
    case et_range:
      putln("Value out of range");
      break;
    }
  }
  return 0;
}
