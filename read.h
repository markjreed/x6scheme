#ifndef __READ_H__
#define __READ_H__ 1
#include "types.h"

error_t parse_error();
void init_parser(char *const string);
void extend_parser(char *const more);  /* append more input, keep position */
void skip_space();
node_t *read_node();
node_t *read_list(char skip);
node_t *read_integer(char base);
node_t *read_symbol();
#endif
