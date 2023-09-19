#include "builtins.h"
#include "chomp.h"
#include "environment.h"
#include "eval.h"
#include "heap.h"
#include "read.h"
#include "symbol.h"
#include "types.h"
#include <stdio.h>

int main() {
  char buffer[81];
  node_t *result = (node_t *)0;
  node_t *expr;
  node_t *env = make_env(nil);

  load_builtins(env);

  for (;;gc(env)) {
    putchar('>');
    putchar(' ');
    if (!fgets(buffer, sizeof(buffer), stdin))
      break;
    chomp(buffer);
    init_parser(buffer);
    while (expr = read_node()) {
      result = eval(expr, env);
      if (!result)
        break;
    }
    if (parse_error() == et_syntax) {
      puts("Syntax error");
      continue;
    }
    switch(eval_error()) {
      case et_ok:
        if (result) {
          print_node(result);
          result = NULL;
        }
        continue;
      case et_syntax:
        puts("Syntax error");
        break;
      case et_arity:
        puts("Wrong number of arguments");
        break;
      case et_type:
        puts("Wrong argument type");
        break;
      case et_undefined:
        puts("Undefined symbol");
        break;
      case et_range:
        puts("Value out of range");
        break;
    }
  }
  return 0;
}
