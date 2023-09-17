#include "environment.h"
#include <stdio.h>

int main() {
  node_t *env = make_env(nil);
  node_t *foo = make_symbol_node("foo");
  node_t *bar = make_symbol_node("bar");
  printf("foo:");
  print_node(foo);
  printf("env:");
  print_node(env);
  make_binding(env, foo, make_integer_node(1));
  printf("after make_binding(env,foo,1):");
  print_node(env);
  printf("getting value of foo:");
  print_node(lookup(env, foo));
  make_binding(env, bar, make_integer_node(2));
  printf("after make_binding(env,bar,2):");
  print_node(env);
  printf("getting value of bar:");
  print_node(lookup(env, bar));
  return 0;
}

