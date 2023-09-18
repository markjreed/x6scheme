#include "builtins.h"
#include "chomp.h"
#include "environment.h"
#include "eval.h"
#include "read.h"
#include "symbol.h"
#include "types.h"
#include <stdio.h>

int main() {
  char buffer[81];
  node_t *result;
  node_t *expr;
  node_t *env = make_env(nil);
  make_binding(env, make_symbol_node("car"), make_native_node("car", builtin_car));
  make_binding(env, make_symbol_node("cdr"), make_native_node("cdr", builtin_cdr));
  make_binding(env, make_symbol_node("cons"), make_native_node("cons", builtin_cons));
  make_binding(env, make_symbol_node("+"), make_native_node("+", builtin_add));
  make_binding(env, make_symbol_node("-"), make_native_node("-", builtin_sub));
  make_binding(env, make_symbol_node("*"), make_native_node("*", builtin_mul));
  make_binding(env, make_symbol_node("/"), make_native_node("/", builtin_div));

  while (1) {
    putchar('>');
    putchar(' ');
    if (!fgets(buffer, sizeof(buffer), stdin))
      break;
    chomp(buffer);
    init_parser(buffer);
    expr = read_node();
    if (!expr) {
      switch (parse_error()) {
        case et_syntax:
          puts("Syntax error.");
          break;
        default:
          continue;
      }
      continue;
    }
    result = eval(expr, env);
    if (result) {
      print_node(result);
    } else {
      switch(eval_error()) {
        case et_ok:
          puts("Unexpected condition: no error but eval returned NULL.");
          return 1;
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
      }
    }
  }
  return 0;
}
