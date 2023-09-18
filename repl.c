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
  node_t *result = (node_t *)0;
  node_t *expr;
  node_t *env = make_env(nil);
  make_binding(env, make_symbol_node("+"), make_native_node("+", builtin_add));
  make_binding(env, make_symbol_node("-"), make_native_node("-", builtin_sub));
  make_binding(env, make_symbol_node("*"), make_native_node("*", builtin_mul));
  make_binding(env, make_symbol_node("/"), make_native_node("/", builtin_div));
  make_binding(env, make_symbol_node("car"), make_native_node("car", builtin_car));
  make_binding(env, make_symbol_node("cdr"), make_native_node("cdr", builtin_cdr));
  make_binding(env, make_symbol_node("cons"), make_native_node("cons", builtin_cons));
  make_binding(env, make_symbol_node("free"), make_native_node("free", builtin_free));
  make_binding(env, make_symbol_node("peek"), make_native_node("peek", builtin_peek));
  make_binding(env, make_symbol_node("poke"), make_native_node("poke", builtin_poke));
  make_binding(env, make_symbol_node("sys"), make_native_node("sys", builtin_sys));
  make_binding(env, make_symbol_node("vpeek"), make_native_node("vpeek", builtin_vpeek));
  make_binding(env, make_symbol_node("vpoke"), make_native_node("vpoke", builtin_vpoke));

  while (1) {
    putchar('>');
    putchar(' ');
    if (!fgets(buffer, sizeof(buffer), stdin))
      break;
    chomp(buffer);
    init_parser(buffer);
    while (expr = read_node()) {
      if (result)
        free_list(result);
      result = eval(expr, env);
      free_list(expr);
      if (!result)
        break;
    }
    switch(eval_error()) {
      case et_ok:
        print_node(result);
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
