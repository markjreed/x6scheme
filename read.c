#include <stdint.h>
#ifdef DEBUG
#include <stdio.h>
#endif
#include <stdlib.h>
#include <string.h>

#include "heap.h"
#include "lists.h"
#include "nonstdio.h"
#include "read.h"
#include "types.h"

static char *buffer;
static uint16_t pos;   /* parser position; uint16_t so buffers may exceed 255 chars.
                          (named 'pos', not 'index', to avoid colliding with the
                          POSIX index() function on hosted builds.) */

static error_t _error;
error_t parse_error() { return _error; }
uint16_t parser_pos(void) { return pos; }

void init_parser(char *const string) {
  buffer = string;
  _error = et_ok;
  pos = 0;
}

/* ASCII/ISO-8859-15 tests: cc65's <ctype.h> assumes PETSCII (see charset.h).
   160 is a non-breaking space in ISO-8859-15 (and shifted space in PETSCII).
   Both CR (the X16's line end, '\n' here) and LF (13 and 10 as numbers, so
   they're right whatever '\n' maps to) count: multi-line input is joined
   with '\n', and files from other systems end lines with LF. */
static char is_space(unsigned char c) {
  return c == ' ' || c == '\t' || c == 13 || c == 10 || c == 160;
}
#define iseol(c) ((c) == 13 || (c) == 10)
#define ascii_tolower(c) ((c) >= 'A' && (c) <= 'Z' ? (c) + ('a' - 'A') : (c))

/* A '.' is the dotted-pair marker only when whitespace (or the end of the
   input) follows it, so names like fizzbuzz.l, a.b or ... are ordinary
   symbols. Skip_space has already run, so whitespace precedes it. */
static char is_dot_token(uint16_t p) {
  return buffer[p] == '.' && (!buffer[p + 1] || is_space(buffer[p + 1]));
}
/* Skip whitespace and ; comments (to the end of the line). */
void skip_space() {
  for (;;) {
    while (buffer[pos] && is_space(buffer[pos]))
      pos++;
    if (buffer[pos] != ';')
      return;
    while (buffer[pos] && !iseol(buffer[pos]))
      pos++;
  }
}

void parser_save(parser_state_t *s) {
  s->buffer = buffer;
  s->pos = pos;
  s->error = _error;
}

void parser_restore(const parser_state_t *s) {
  buffer = s->buffer;
  pos = s->pos;
  _error = s->error;
}

#ifdef DEBUG
static int rn_level = 0;
#endif

/*
 * Reader shorthand: after a prefix character ('x, `x, ,x, ,@x) read the
 * next datum and wrap it as (name datum). Built in explicit, ordered steps:
 * read_node() advances the parser and allocates, so it must not be
 * interleaved with other allocations in one C expression. Intermediates are
 * rooted across each allocation. Returns NULL (error already set) if the
 * datum couldn't be read.
 */
static node_t *read_prefixed(const char *name) {
  node_t *sym, *datum, *tail, *result;
  sym = make_symbol_node(name);
  gc_push_root(sym);
  datum = read_node();
  if (!datum) {                  /* propagate parse error/incomplete */
    gc_pop_root();
    return NULL;
  }
  gc_push_root(datum);
  tail = cons(datum, nil);
  gc_push_root(tail);
  result = cons(sym, tail);
  gc_pop_root(); gc_pop_root(); gc_pop_root();
  return result;
}

node_t *read_node() {
  node_t *result;
#ifdef DEBUG
  char i;
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  rn_level++;
  printf("into read_node(\"%s\"); result unset\n", buffer+pos);
#endif

  skip_space();
  if (!buffer[pos]) {
    _error = et_ok;
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("read_node: end of buffer; result = NULL\n");
#endif 
    result = NULL;
  } else {
    if (buffer[pos] >= '0' && buffer[pos] <= '9') {
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("read_node: result = read_integer()\n");
#endif
      result = read_integer(10);
    } else if (buffer[pos] == '-' && buffer[pos + 1] &&
               buffer[pos + 1] >= '0' && buffer[pos + 1] <= '9') {
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("read_node: result = read_integer()\n");
#endif
      result = read_integer(10);
    } else {
      switch (buffer[pos]) {
      case ')':
        _error = et_syntax;
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("read_node: ')' at start of expr, result=NULL, syntax error\n");
#endif
        result = NULL;
        break;
      case '(':
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("read_node: '(' at start of expr, result=read_list()\n");
#endif
        result = read_list(0);
        break;
      case '$':
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("read_node: '$' at start of expr, result=read_integer(16)\n");
#endif
        pos++;
        result = read_integer(16);
        break;
      case '%':
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("read_node: '%' at start of expr, result=read_integer(2)\n");
#endif
        pos++;
        result = read_integer(2);
        break;
      case '\'':
        pos++;
        result = read_prefixed("quote");
        break;
      case '`':
        pos++;
        result = read_prefixed("quasiquote");
        break;
      case ',':
        pos++;
        if (buffer[pos] == '@') {
          pos++;
          result = read_prefixed("unquote-splicing");
        } else {
          result = read_prefixed("unquote");
        }
        break;
      default:
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("read_node: result = read_symbol()\n");
#endif
        if (is_dot_token(pos)) {
          /* a lone dot outside the cdr position of a list, e.g. (. a) */
          _error = et_syntax;
          result = NULL;
          break;
        }
        result = read_symbol();
      }
    }
  }
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("read_node: returning "); print_node(result);
  rn_level--;
#endif 
  return result;
}

node_t *read_list(char skip) {
  node_t *list = NULL;
  char rooted = 0;   /* did we gc_push_root(list)? popped once at return */
#ifdef DEBUG
  char i;
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("into read_list(skip=%d): \"%s\")\n", skip, buffer+pos);
  rn_level++;
#endif 

  _error = et_ok;
  skip_space();
  if (!skip && buffer[pos] != '(') {
    _error = et_syntax;
  } else if (!buffer[pos]) {
    _error = et_incomplete;
  }
  if (!_error) {

    if (!skip) {
      pos++;
      skip_space();
    }

    if (buffer[pos] == ')') {
      pos++;
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("Saw immediate ). Skip is %d\n", skip);
#endif 
      list = nil;
    } else {
      /* Build the pair with cons so car/cdr start as nil — NEVER leave a
         heap pair with uninitialized slots, or a GC triggered by the
         recursive read_node() below would follow garbage pointers. Root it
         across those allocating reads so it isn't swept out from under us.
         The matching gc_pop_root() is at the single exit below. */
      list = cons(nil, nil);
      gc_push_root(list);
      rooted = 1;
      if (!(car(list) = read_node())) {
        /* Preserve et_incomplete (needs more input) set by the child;
           only report a hard syntax error if none was set. */
        if (_error == et_ok)
          _error = et_syntax;
        list = NULL;
      }
#ifdef DEBUG
      if (list && nilp(car(list))) {
        for (i=0; i<rn_level; ++i) chrout('>');
        printf("set car of list to nil\n");
      }
#endif

      if (!_error) {
        skip_space();
        if (!buffer[pos]) {
          _error = et_incomplete;
          list = NULL;
        } else {
          if (buffer[pos] == ')') {
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("Saw ) after reading car; skip is %d\n", skip);
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("car:"); print_node(car(list));
#endif
            pos++;
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("setting cdr to nil\n");
#endif
              cdr(list) = nil;
          } else if (is_dot_token(pos)) {
            pos++;
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("improper list: setting cdr to read_node()\n");
#endif
            if (!(cdr(list) = read_node())) {
              if (_error == et_ok)
                _error = et_syntax;
              list = NULL;
            } else {
              /* the dotted tail must be followed by the closing paren */
              skip_space();
              if (buffer[pos] == ')') {
                pos++;
              } else {
                _error = buffer[pos] ? et_syntax : et_incomplete;
                list = NULL;
              }
            }
          } else {
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("proper list: setting cdr to read_list(1)\n");
#endif
            if (!(cdr(list) = read_list(1))) {
              if (_error == et_ok)
                _error = et_syntax;
              list = NULL;
            } else {
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("proper list: got cdr:"); print_node(cdr(list));
#endif
            }
          }
        }
      }
    }
  }
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("read_list: returning "); print_node(list);
  rn_level--;
#endif
  if (rooted)
    gc_pop_root();
  return list;
}

/*
 * Read an integer in the given base. Integers are 16-bit (see types.h):
 *  - decimal must fit -32768..32767;
 *  - hex ($) and binary (%) may use all 16 bits, up to $FFFF, and wrap to
 *    the signed value, so addresses like $9FB5 can be written directly
 *    (peek, poke and sys treat them as unsigned).
 * Anything larger is a range error.
 */
node_t *read_integer(char base) {
  uint16_t mag = 0;
  uint16_t limit;
  int8_t digit;
  char negative = 0;
  char ch;
  skip_space();
  if (buffer[pos] == '-') {
    negative = 1;
    pos++;
  }
  /* largest magnitude allowed */
  limit = base != 10 ? 0xFFFFu : negative ? 0x8000u : 0x7FFFu;
  for (; (ch = buffer[pos]); pos++) {
    if (ch >= '0' && ch <= '9')
      digit = ch - '0';
    else if (ch >= 'a' && ch <= 'z')
      digit = ch - 'a' + 10;
    else if (ch >= 'A' && ch <= 'Z')
      digit = ch - 'A' + 10;
    else
      break;
    if (digit >= base ||
        mag > (uint16_t)((limit - (uint16_t)digit) / (uint16_t)base)) {
      _error = et_range;
      return NULL;
    }
    mag = mag * base + digit;
  }
  return make_integer_node((integer_t)(negative ? 0u - mag : mag));
}

node_t *read_symbol() {
  char in_pipes = 0;
  char backslash = 0;
  char copy[80];
  char p = 0;
  skip_space();
  while (buffer[pos] && p < sizeof(copy)) {
    char ch = buffer[pos++];
    if (backslash) {
      copy[p++] = ch;
      backslash = 0;
      continue;
    }
    if (ch == 92) {
      backslash = 1;
      continue;
    }
    if (ch == '|') {
      in_pipes = 1 - in_pipes;
      continue;
    }
    if (in_pipes) {
      copy[p++] = ch;
      continue;
    }
    if (is_space(ch) || ch == '(' || ch == ')' || ch == ';') {
      pos--;
      break;
    }
    copy[p++] = ascii_tolower(ch);
  }
  copy[p] = '\0';
  return make_symbol_node(copy);
}
