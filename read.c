#include <ctype.h>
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
static uint8_t index;

static error_t _error;
error_t parse_error() { return _error; }

void init_parser(char *const string) {
  buffer = string;
  _error = et_ok;
  index = 0;
}

#define isspace(c) ((c) == ' ' || (c) == '\t' || (c) == 160)
void skip_space() {
  while (buffer[index] && isspace(buffer[index])) {
    index++;
  }
}

#ifdef DEBUG
static int rn_level = 0;
#endif

node_t *read_node() {
  node_t *result;
#ifdef DEBUG
  char i
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("into read_node(\"%s\")\n", buffer+index);
  rn_level++;
#endif

  skip_space();
  if (!buffer[index]) {
    _error = et_ok;
    result = NULL;
  } else {
    if (buffer[index] >= '0' && buffer[index] <= '9') {
      result = read_integer(10);
    } else if (buffer[index] == '-' && buffer[index + 1] &&
               buffer[index + 1] >= '0' && buffer[index + 1] <= '9') {
      result = read_integer(10);
    } else {
      switch (buffer[index]) {
      case ')':
        _error = et_syntax;
        result = NULL;
        break;
      case '(':
        result = read_list(0);
        break;
      case '$':
        index++;
        result = read_integer(16);
        break;
      case '%':
        index++;
        result = read_integer(2);
        break;
      case '\'':
        index++;
        return cons(make_symbol_node("quote"), cons(read_node(), nil));
      default:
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
#ifdef DEBUG
  char i;
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("into read_list(skip=%d): \"%s\")\n", skip, buffer+index);
  rn_level++;
#endif 

  _error = et_ok;
  skip_space();
  if (!skip && buffer[index] != '(') {
    _error = et_syntax;
  } else if (!buffer[index]) {
    _error = et_syntax;
  }
  if (!_error) {

    if (!skip) {
      index++;
      skip_space();
    }

    if (buffer[index] == ')') {
      index++;
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("Saw immediate ). Skip is %d\n", skip);
#endif 
      list = nil;
    } else {
      list = make_node(nt_pair);
      if (!(car(list) = read_node())) {
        free(list);
        _error = et_syntax;
        list = NULL;
      }
      if (nilp(car(list))) {
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("set car of list to nil\n");
#endif
      }

      if (!_error) {
        skip_space();
        if (!buffer[index]) {
          _error = et_syntax;
          list = NULL;
        } else {
          if (buffer[index] == ')') {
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
            index++;
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("setting cdr to nil\n");
#endif
              cdr(list) = nil;
          } else if (buffer[index] == '.') {
            index++;
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("improper list: setting cdr to read_node()\n");
#endif
            if (!(cdr(list) = read_node())) {
              free(list);
              _error = et_syntax;
              list = NULL;
            }
          } else {
#ifdef DEBUG
  for (i=0; i<rn_level; ++i) {
    chrout('>');
  }
  printf("proper list: setting cdr to read_list(1)\n");
#endif
            if (!(cdr(list) = read_list(1))) {
              free(list);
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
  return list;
}

node_t *read_integer(char base) {
  node_t *node = NULL;
  int8_t digit = -1;
  int8_t negative = 0;
  skip_space();
  if (buffer[index] == '-') {
    negative = 1;
    index++;
  }
  for (node = make_integer_node(0); buffer[index]; index++) {
    if (buffer[index] >= '0' && buffer[index] <= '9') {
      digit = buffer[index] - '0';
    } else if (buffer[index] >= 'a' && buffer[index] <= 'z') {
      digit = buffer[index] - 'a' + 10;
    } else if (buffer[index] >= 'A' && buffer[index] <= 'Z') {
      digit = buffer[index] - 'A' + 10;
    } else {
      break;
    }
    if (digit < 0 || digit >= base) {
      _error = et_range;
      free(node);
      return NULL;
    }
    node->value.integer = node->value.integer * base + digit;
  }
  if (negative)
    node->value.integer = -node->value.integer;
  return node;
}

node_t *read_symbol() {
  char in_pipes = 0;
  char backslash = 0;
  char copy[80];
  char p = 0;
  skip_space();
  while (buffer[index] && p < sizeof(copy)) {
    char ch = buffer[index++];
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
    if (isspace(ch) || ch == '.' || ch == '(' || ch == ')') {
      index--;
      break;
    }
    copy[p++] = tolower(ch);
  }
  copy[p] = '\0';
  return make_symbol_node(copy);
}
