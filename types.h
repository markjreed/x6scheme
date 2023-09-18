#ifndef _TYPES_H_
#define _TYPES_H_ 1
#include <stdint.h>

typedef enum node_type_t {
   nt_nil,
   nt_integer,
   nt_symbol,
   nt_pair,
   nt_function
} node_type_t;

typedef enum error_t {
  et_ok = 0,
  et_syntax,
  et_arity,
  et_type,
  et_undefined,
  et_range
} error_t;
struct pair_t;
struct symbol_t;
struct function_t;

typedef struct node_t {
  node_type_t type;
  union {
    struct pair_t *pair;
    struct symbol_t *symbol;
    long integer;
    struct function_t *function;
  } value;
} node_t;

typedef struct pair_t {
  node_t *car;
  node_t *cdr;
} pair_t;

typedef struct symbol_t {
  const char *string;
  char identifier;
  struct symbol_t *next;
} symbol_t;

typedef struct function_t {
  struct symbol_t *name;
  char is_native;
  union {
    struct node_t *(*native)();
    node_t *closure;
  } body;
} function_t;

typedef struct jump_t {
  char jmp_opcode;
  uint16_t address;
} jump_t;

node_t *make_node(node_type_t type);
pair_t *make_pair();
node_t *make_integer_node(const long value);
node_t *make_symbol_node(const char *value);
node_t *make_native_node(const char *name, node_t *(*func)(node_t *));
node_t *make_closure_node(char *name, node_t *env, node_t *args, node_t *body);
#endif
