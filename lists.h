#ifndef __LISTS_H__
#define __LISTS_H__ 1
#include "types.h"

#define car(p) ((p)->value.pair.car)
#define cdr(p) ((p)->value.pair.cdr)
#define nilp(node) ((node)->type == nt_nil)
#define pairp(node) ((node)->type == nt_pair)

extern node_t *const nil;
node_t *cons(node_t *const car_value, node_t *const cdr_value);
void print_node(node_t *node);
char listp(node_t *head);
int length(node_t *head);
#endif
