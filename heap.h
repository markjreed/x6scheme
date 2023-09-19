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
#endif
