#include "charset.h"   /* outside the guard: the charmap is per .c file */
#ifndef _TYPES_H_
#define _TYPES_H_ 1
#include <stdint.h>

typedef char node_type_t;
#define nt_nil      0
#define nt_integer  1
#define nt_symbol   2
#define nt_pair     4
#define nt_closure  8
#define nt_builtin  9
#define nt_macro    10   /* same layout as nt_closure; args are not evaluated */
#define nt_unspecified 11 /* the single static "no value" node; see lists.c */

extern char *node_types[];

typedef char error_t;
#define  et_ok         0
#define  et_syntax     1
#define  et_arity      2
#define  et_type       3
#define  et_undefined  4
#define  et_range      5
#define  et_incomplete 6  /* expression spans multiple lines; need more input */
#define  et_depth      7  /* recursion too deep: C stack or GC root stack nearly full */
#define  et_io         8  /* file couldn't be opened or read (load) */

struct node_t;
typedef struct pair_t {
  struct node_t *car;
  struct node_t *cdr;
} pair_t;

typedef struct node_t *(*function_t)();

typedef struct symbol_t {
  char *string;
  struct symbol_t *next;
  function_t builtin;   /* non-NULL => this symbol names a builtin function */
  char needs_pipes;
  char bound;           /* set once make_binding has ever bound this symbol;
                           if 0, no environment lookup can possibly succeed */
} symbol_t;

/* Integers are 16-bit: cc65's 32-bit long support costs ~1.1 KB of runtime
   library plus bulky inline code, and is slow. Results that don't fit are
   a range error (later: promoted to float). */
typedef int16_t integer_t;
#define INTEGER_MIN (-32767 - 1)
#define INTEGER_MAX 32767

typedef struct node_t {
  node_type_t type;
  union {
    struct pair_t pair;
    struct symbol_t *symbol;
    function_t function;
    integer_t integer;
  } value;
} node_t;

node_t *make_node(node_type_t type);
node_t *make_integer_node(const integer_t value);
node_t *make_symbol_node(const char *value);
node_t *make_closure_node(node_t *env, node_t *args, node_t *body);
node_t *make_builtin_node(function_t func);
#endif
