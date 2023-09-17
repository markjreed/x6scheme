#include "chomp.h"
#include "environment.h"
#include "eval.h"
#include "read.h"
#include "types.h"
#include <stdio.h>

int main() {
  char buffer[81];
  node_t *result;
  node_t *expr;
  node_t *env = make_env(nil);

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
          printf("Unexpected condition: read returned NULL but parse_error is %d.", parse_error());
          return 1;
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
