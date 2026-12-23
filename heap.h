#ifndef __HEAP_H__
#define __HEAP_H__ 1
#include "types.h"

/* A heap block is just a node (5 bytes on the 6502). GC bookkeeping lives
   in spare bits of the type byte (mark) and, for free blocks, in the
   otherwise-unused payload (free-list link). See heap.c. */
typedef node_t block_t;

int blocks_available();
node_t *make_node(node_type_t t);
void gc(node_t *env);
void mark_reachable(node_t *head);
void gc_reserve(unsigned n);     /* make n blocks available now (collecting if needed) */
extern unsigned char gc_inhibit; /* nonzero: make_node must not collect */
void gc_wb(node_t *n);          /* write barrier: after storing into n's car/cdr */
extern unsigned char gc_seal_wanted;
#define gc_seal_request() (gc_seal_wanted = 1)  /* the next gc() makes the live nodes permanent */

/* GC roots for mid-expression (emergency) collection in make_node(). */
#define MAX_GC_ROOTS 192   /* also in rootglue.s */
/* eval() returns et_depth once fewer than this many root slots are left,
   leaving room for the pushes made between two nested eval() calls
   (eval_args, apply, macro expansion, quasiquote). */
#define EVAL_ROOT_HEADROOM 24
void gc_set_base(node_t *env);   /* set the always-live base root (global env) */
node_t *gc_get_base(void);       /* the global env (for load) */
void gc_push_root(node_t *n);    /* protect a node being built */
void gc_pop_root(void);
unsigned char gc_root_mark(void);        /* current root-stack depth */
void gc_root_reset(unsigned char mark);  /* pop back to a saved depth */
void gc_set_root(unsigned char i, node_t *n); /* replace root slot i (from gc_root_mark before its push) */          /* stop protecting the most recent root */
node_t *gc_set_cur_env(node_t *env); /* set active frame root; returns previous */
node_t *gc_get_cur_env(void);
#endif
