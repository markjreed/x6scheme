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

void skip_space() {
  while (buffer[index] && (buffer[index] == ' ' || buffer[index] == '\t' || buffer[index] == 160)) {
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
      return read_integer();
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

node_t *read_integer() {
  node_t *node;
//   printf("into read_integer()\n");
  skip_space();
  if (buffer[index] < '0' || buffer[index] > '9') {
    _error = et_syntax;
    return NULL;
  }
  node = make_node(nt_integer);
  node->value.integer = buffer[index++] - '0';
  while (buffer[index] >= '0' && buffer[index] <= '9') {
    node->value.integer = node->value.integer * 10 + buffer[index++] - '0';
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
    if (ch == ' ' || ch == '\t' || ch=='.' || ch=='(' || ch==')') {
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
