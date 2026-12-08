#ifndef __READ_H__
#define __READ_H__ 1
#include "types.h"

uint16_t parser_pos(void);  /* current parse position (debugging/tests) */
error_t parse_error();
void init_parser(char *const string);

/* The parser keeps its state in statics. A builtin that parses (load) runs
   in the middle of the REPL's own parse, so it saves and restores it. */
typedef struct parser_state_t {
  char *buffer;
  uint16_t pos;
  error_t error;
} parser_state_t;
void parser_save(parser_state_t *s);
void parser_restore(const parser_state_t *s);
void skip_space();
node_t *read_node();
node_t *read_list(char skip);
node_t *read_integer(char base);   /* hex ($) and binary (%) literals */
node_t *read_decimal(void);        /* integer or float */
node_t *read_symbol();
#endif
