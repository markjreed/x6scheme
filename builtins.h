#ifndef __BUILTINS_H__
#define __BUILTINS_H__ 1
#include "types.h"

typedef struct spec_t {
  char nargs;
  node_type_t type;
} spec_t;
void load_builtins(node_t *env);
node_t *builtin_banner(node_t *args);
node_t *builtin_version(node_t *args);
node_t *builtin_load(node_t *args);   /* load.c */
node_t *builtin_explode(node_t *args);
node_t *builtin_implode(node_t *args);
node_t *builtin_free(node_t *args);

#endif
