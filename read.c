#include <ctype.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "lists.h"
#include "read.h"
#include "types.h"

static char *buffer;
static uint8_t index;

static error_t _error;
error_t parse_error() {
  return _error;
}

void init_parser(char *const string) {
  buffer = string;
  index = 0;
}

#define isspace(c) ((c)==' ' || (c)=='\t' || (c)==160)
void skip_space() {
  while (buffer[index] && isspace(buffer[index])) {
    index++;
  }
}

node_t *read_node() {
  skip_space();
//   printf("Into read_node(); buffer[index]=='%c'\n", buffer[index]);
  if (!buffer[index])
    return NULL;
  switch (buffer[index]) {
    case ')':
      return nil;
    case '(':
      return read_list(0);
    case '0':
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7':
    case '8':
    case '9':
      return read_integer(10);
    case '$':
      index++;
      return read_integer(16);
    case '%':
      index++;
      return read_integer(2);
    default:
      return read_symbol();
  }
}

node_t *read_list(char skip) {
  node_t *list;
  skip_space();
//   printf("Into read_list(); buffer[index]=='%c'\n", buffer[index]);
  if (!skip && buffer[index] != '(') {
    _error = et_syntax;
    return NULL;
  }
  if (!buffer[index]) {
    _error = et_syntax;
    return NULL;
  }
  if (!skip)
    index++;
  list = make_node(nt_pair);
  list->value.pair = make_pair();
  if (!(list->value.pair->car = read_node())) {
    free(list->value.pair);
    free(list);
    _error = et_syntax;
    return NULL;
  }
  skip_space();
  if (!buffer[index]) {
    _error = et_syntax;
    return NULL;
  }
  if (buffer[index] == '.') {
    index++;
    if (!(list->value.pair->cdr = read_node())) {
      free(list->value.pair);
      free(list);
      _error = et_syntax;
      return NULL;
    }
  } else if (buffer[index] == ')') {
    index++;
    list->value.pair->cdr = nil;
  } else {
    if (!(list->value.pair->cdr = read_list(1))) {
      free(list->value.pair);
      free(list);
      _error = et_syntax;
      return NULL;
    }
  }
  if (list->value.pair->car->type == nt_nil) {
    free(list->value.pair->car);
    free(list->value.pair);
    free(list);
    return nil;
  }
  return list;
}

node_t *read_integer(char base) {
  node_t *node = NULL;
  int8_t digit = -1;
//   printf("into read_integer()\n");
  skip_space();
  for (node = make_integer_node(0); buffer[index]; index++) {
    if (buffer[index] >= '0' && buffer[index] <= '9') {
      digit = buffer[index] - '0';
    } else if (buffer[index] >= 'a' && buffer[index] <= 'z') {
      digit = buffer[index] - 'a' + 10;
    } else if (buffer[index] >= 'A' && buffer[index] <= 'Z') {
      digit = buffer[index] - 'A' + 10;
    } else {
      return node;
    }
    if (digit < 0 || digit >= base) {
      _error = et_range;
      free(node);
      return NULL;
    }
    node->value.integer = node->value.integer * base + digit;
  }
  return node;
}

node_t *read_symbol() {
  char in_pipes = 0;
  char copy[80];
  char p=0;
//   printf("into read_symbol()\n");
  skip_space();
  while (buffer[index] && p < sizeof(copy)) {
    char ch = buffer[index++];
    if (ch == '|') {
      in_pipes = 1 - in_pipes;
      continue;
    }
    if (in_pipes) {
      copy[p++] = ch;
      continue;
    }
    if (isspace(ch) || ch=='.' || ch=='(' || ch==')') {
      index--;
      break;
    }
    copy[p++] = tolower(ch);
  }
  copy[p] = '\0';
  if (0 == strcasecmp(copy, "nil"))
    return nil;
//  if (0 == strlen(copy))
//     printf("Warning: made symbol of the empty string.");

  return make_symbol_node(copy);
}
