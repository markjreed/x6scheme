#ifndef __HEAP_H__
#define __HEAP_H__ 1
#include "types.h"

typedef struct block_t {
  struct block_t *next;
  char marked;
  node_t data;
} block_t;

int blocks_available();
node_t *make_node(node_type_t t);
void gc(node_t *env);

/* GC roots for mid-expression (emergency) collection in make_node(). */
void gc_set_base(node_t *env);   /* set the always-live base root (global env) */
void gc_push_root(node_t *n);    /* protect a node being built */
void gc_pop_root(void);          /* stop protecting the most recent root */
node_t *gc_set_cur_env(node_t *env); /* set active frame root; returns previous */
node_t *gc_get_cur_env(void);
#endif
