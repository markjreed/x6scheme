#ifndef __LISTS_H__
#define __LISTS_H__ 1
#include "types.h"

#define car(p) ((p)->value.pair.car)
#define cdr(p) ((p)->value.pair.cdr)
#define nilp(node) ((node)->type == nt_nil)
#define pairp(node) ((node)->type == nt_pair)

extern node_t *true;
extern node_t *const nil;
extern node_t *const unspecified;   /* "no value"; the REPL doesn't print it */
#define false nil

node_t *cons(node_t *const car_value, node_t *const cdr_value);
void print_node(node_t *node);
void display_node(node_t *node);  /* raw symbol names, no newline */
char listp(node_t *head);
int length(node_t *head);
node_t *builtin_reverse(node_t *args);
node_t *builtin_append(node_t *args);

#define caar(l) (car(car(l)))
#define cadr(l) (car(cdr(l)))
#define cdar(l) (cdr(car(l)))
#define cddr(l) (cdr(cdr(l)))
#define caaar(l) (car(car(car(l))))
#define caadr(l) (car(car(cdr(l))))
#define cadar(l) (car(cdr(car(l))))
#define caddr(l) (car(cdr(cdr(l))))
#define cdaar(l) (cdr(car(car(l))))
#define cdadr(l) (cdr(car(cdr(l))))
#define cddar(l) (cdr(cdr(car(l))))
#define cdddr(l) (cdr(cdr(cdr(l))))

#endif
