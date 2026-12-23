#include "charset.h"   /* outside the guard: the charmap is per .c file */
#ifndef _TYPES_H_
#define _TYPES_H_ 1
#include <stddef.h>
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
/* A float is the ROM math library's 5-byte packed format (exponent, then a
   32-bit mantissa with the sign in its top bit), split over two nodes so
   every other node stays 5 bytes: the nt_float node holds a pointer to an
   nt_floatext node plus bytes 0-1, the extension holds bytes 2-4. See fp.c. */
#define nt_float    12
#define nt_floatext 13
/* A closure or macro body that lives in a RAM bank as a compact image and is
   rebuilt in the heap when needed; see page.c. car = the rebuilt body, or
   nil; cdr holds the image address and a "used" bit as a raw 16-bit word. */
#define nt_paged    14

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
struct symbol_t;
typedef struct pair_t {
  struct node_t *car;
  struct node_t *cdr;
} pair_t;

typedef struct node_t *(*function_t)();
/* Per-symbol data, kept in the payload of the symbol's own node. */
typedef struct symflags_t {
  function_t builtin;   /* non-NULL => this symbol names a builtin function */
  char flags;           /* SYM_PIPES, SYM_SPECIAL */
  char bound;           /* set once make_binding has ever bound this symbol;
                           if 0, no environment lookup can possibly succeed */
} symflags_t;



/* Integers are 16-bit: cc65's 32-bit long support costs ~1.1 KB of runtime
   library plus bulky inline code, and is slow. Results that don't fit are
   a range error (later: promoted to float). */
typedef int16_t integer_t;
#define INTEGER_MIN (-32767 - 1)
#define INTEGER_MAX 32767

typedef struct node_t {
  node_type_t type;
  union {
    integer_t integer;   /* first, so static nodes can be initialized */
    struct pair_t pair;
    struct symflags_t sym;   /* nt_symbol: see symbol_t below */
    function_t function;
    struct { struct node_t *ext; unsigned char b[2]; } fl;  /* nt_float */
    unsigned char b[4];                                     /* nt_floatext */
  } value;
} node_t;
/*
 * A symbol is its name, the symbol-table link, and the ONE node that stands
 * for it everywhere: the reader, make_symbol_node, explode and gensym all
 * return &node, so a mention costs no node-heap block and symbols compare
 * by node pointer. The node lives outside the node heap, so the GC never
 * marks or frees it (mark_reachable skips non-heap nodes).
 *
 * The node doesn't point back at its symbol_t: since it sits at a fixed
 * offset inside it, sym_of() finds the symbol by subtracting that offset.
 * That leaves the node's 4-byte payload free for the per-symbol fields
 * (symflags_t), so symbol_t is 9 bytes on the 6502. Consequence: every
 * nt_symbol node MUST be one embedded in a symbol_t; never make one with
 * make_node (host test builds panic if you try).
 */
typedef struct symbol_t {
  char *string;
  struct symbol_t *next;
  struct node_t node;
} symbol_t;
#define symbol_node(s)      (&(s)->node)
#define sym_of(n)           ((symbol_t *)((char *)(n) - offsetof(symbol_t, node)))
/* A symbol's name as a NUL-terminated string. A name copied into the names
   bank (symbol.c) comes back in a shared buffer, valid until the next
   sym_name call: copy it before asking for another. */
const char *sym_text(struct symbol_t *s);
#define sym_name(n)         ((char *)sym_text(sym_of(n)))
#define sym_builtin(s)      ((s)->node.value.sym.builtin)
#define sym_flags(s)        ((s)->node.value.sym.flags)
#define SYM_PIPES    1   /* name must print as |...| */
#define SYM_SPECIAL  2   /* names a special form (quote, if, lambda, ...) */
/* Bits 2-4: which two-argument integer fast path eval uses for a call to
   this builtin (0 = none); see eval_init and the named-call path. */
#define SYM_OP_SHIFT 2
#define SYM_OP_MASK  (7 << SYM_OP_SHIFT)
#define sym_op(s)    ((sym_flags(s) & SYM_OP_MASK) >> SYM_OP_SHIFT)
#define sym_needs_pipes(s)  (sym_flags(s) & SYM_PIPES)
#define sym_special(s)      (sym_flags(s) & SYM_SPECIAL)
#define sym_bound(s)        ((s)->node.value.sym.bound)

node_t *make_node(node_type_t type);
node_t *make_integer_node(const integer_t value);
node_t *make_symbol_node(const char *value);
node_t *make_closure_node(node_t *env, node_t *args, node_t *body);
node_t *make_builtin_node(function_t func);
#endif
