#line 1 "environment.c"
#line 48 "/opt/homebrew/Cellar/cc65/2.19-3669-g84bcd53c4/share/cc65/include/stdint.h"
typedef signed char int8_t;
typedef int int16_t;
typedef long int32_t;
typedef unsigned char uint8_t;
typedef unsigned uint16_t;
typedef unsigned long uint32_t;
#line 66 "/opt/homebrew/Cellar/cc65/2.19-3669-g84bcd53c4/share/cc65/include/stdint.h"
typedef signed char int_least8_t;
typedef int int_least16_t;
typedef long int_least32_t;
typedef unsigned char uint_least8_t;
typedef unsigned uint_least16_t;
typedef unsigned long uint_least32_t;
#line 84 "/opt/homebrew/Cellar/cc65/2.19-3669-g84bcd53c4/share/cc65/include/stdint.h"
typedef signed char int_fast8_t;
typedef int int_fast16_t;
typedef long int_fast32_t;
typedef unsigned char uint_fast8_t;
typedef unsigned uint_fast16_t;
typedef unsigned long uint_fast32_t;
#line 102 "/opt/homebrew/Cellar/cc65/2.19-3669-g84bcd53c4/share/cc65/include/stdint.h"
typedef int intptr_t;
typedef unsigned uintptr_t;






typedef long intmax_t;
typedef unsigned long uintmax_t;
#line 145 "/opt/homebrew/Cellar/cc65/2.19-3669-g84bcd53c4/share/cc65/include/stdint.h"

#line 4 "types.h"

typedef char node_type_t;
#line 13 "types.h"
extern char *node_types[];

typedef char error_t;
#line 23 "types.h"
struct node_t;
typedef struct pair_t {
  struct node_t *car;
  struct node_t *cdr;
} pair_t;

typedef struct symbol_t {
  unsigned char *string;
  struct symbol_t *next;
  char needs_pipes;
} symbol_t;

typedef struct node_t *(*function_t)();

typedef struct node_t {
  node_type_t type;
  union {
    struct pair_t pair;
    struct symbol_t *symbol;
    function_t function;
    long integer;
  } value;
} node_t;

typedef struct jump_t {
  char jmp_opcode;
  uint16_t address;
} jump_t;

node_t *make_node(node_type_t type);
node_t *make_integer_node(const long value);
node_t *make_symbol_node(const char *value);
node_t *make_closure_node(node_t *env, node_t *args, node_t *body);
node_t *make_builtin_node(function_t func);

#line 4 "lists.h"






extern node_t *true;
extern node_t *const nil;


node_t *cons(node_t *const car_value, node_t *const cdr_value);
void print_node(node_t *node);
char listp(node_t *head);
int length(node_t *head);
#line 33 "lists.h"

#line 4 "environment.h"

node_t *make_env(node_t *parent);
node_t *find_binding(node_t *env, node_t *symbol);
node_t *lookup(node_t *env, node_t *symbol);

error_t make_binding(node_t *env, node_t *symbol, node_t *value);

error_t set_binding(node_t *env, node_t *symbol, node_t *value);
void remove_binding(node_t *env, node_t *symbol);

#line 2 "environment.c"

node_t *make_env(node_t *parent) { return cons(parent, nil); }


static node_t *find_local_binding(node_t *env, node_t *symbol) {
  node_t *bindings = ((env)->value.pair.cdr);
  while (!((bindings)->type == 0)) {
    node_t *binding = ((bindings)->value.pair.car);
    if (((binding)->value.pair.car)->value.symbol == symbol->value.symbol)
      return binding;
    bindings = ((bindings)->value.pair.cdr);
  }
  return nil;
}


node_t *find_binding(node_t *env, node_t *symbol) {
  node_t *binding = find_local_binding(env, symbol);
  if (!((binding)->type == 0))
    return binding;

  node_t *parent = ((env)->value.pair.car);
  if (((parent)->type == 0))
    return nil;

  return find_binding(parent, symbol);
}

node_t *lookup(node_t *env, node_t *symbol) {
  node_t *binding = find_binding(env, symbol);
  if (!((binding)->type == 0))
    return ((binding)->value.pair.cdr);
  return (node_t *)0;
}



error_t make_binding(node_t *env, node_t *symbol, node_t *value) {
  node_t *binding = find_local_binding(env, symbol);
  if (!((binding)->type == 0)) {
    ((binding)->value.pair.cdr) = value;
  } else {
    binding = cons(symbol, value);
    ((env)->value.pair.cdr) = cons(binding, ((env)->value.pair.cdr));
  }
  return 0;
}



error_t set_binding(node_t *env, node_t *symbol, node_t *value) {
  node_t *binding = find_binding(env, symbol);
  if (((binding)->type == 0))
    return 4;
  ((binding)->value.pair.cdr) = value;
  return 0;
}

void remove_binding(node_t *env, node_t *symbol) {
  node_t *bindings = ((env)->value.pair.cdr);
  node_t *prev = env;

  while (!((bindings)->type == 0)) {
    node_t *binding = ((bindings)->value.pair.car);
    node_t *sym = ((binding)->value.pair.car);
    if (sym->value.symbol == symbol->value.symbol) {
      ((prev)->value.pair.cdr) = ((bindings)->value.pair.cdr);
      return;
    }
    prev = bindings;
    bindings = ((bindings)->value.pair.cdr);
  }
}
