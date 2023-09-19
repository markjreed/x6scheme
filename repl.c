#include "builtins.h"
#include "chomp.h"
#include "environment.h"
#include "eval.h"
#include "heap.h"
#include "read.h"
#include "symbol.h"
#include "types.h"
#include "nonstdio.h"

int main() {
  char buffer[81];
  node_t *result = (node_t *)0;
  node_t *expr;
  node_t *env = make_env(nil);

  load_builtins(env);

  for (;;gc(env)) {
    chrout('>');
    chrout(' ');
    if (!getline(buffer, sizeof(buffer)))
      break;
    chomp(buffer);
    init_parser(buffer);
    while (expr = read_node()) {
      putstr("expr:");
      print_node(expr);
      result = eval(expr, env);
      if (!result)
        break;
    }
    if (parse_error() == et_syntax) {
      putln("Syntax error");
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
        putln(undefined_symbol()->string);
        break;
      case et_range:
        putln("Value out of range");
        break;
    }
  }
  return 0;
}
