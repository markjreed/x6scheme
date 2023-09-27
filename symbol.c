#include "nonstdio.h"
#include "types.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* maintain the list of interned symbols */
symbol_t *symbols = (symbol_t *)0;

/* extra characters considered alphabetic for symbol purposes */
char extended_alpha[] = "+-*/@#$%^&_=<>~.?![]{}";

char issymalpha(char ch) {
  char *p;
  char result = 0;

  if (ch >= 'a' && ch <= 'z')
    result = 1;
  else
    for (p=extended_alpha; *p; ++p) 
      if (*p == ch) {
        result = 1;
        break;
      }
  return result;
}

symbol_t *intern(const char *string) {
  symbol_t *p;
  char needs_pipes;
  char *s = (char *)string;

  if (!(needs_pipes = !issymalpha(*s++))) {
    while (*s) {
      if (!issymalpha(*s) && !isdigit(*s)) {
        needs_pipes = 1;
        break;
      }
      s++;
    }
  }
  for (p = symbols; p; p = p->next) {
    if (needs_pipes == p->needs_pipes) {
      if (0==strcmp(p->string, string) ||
           (!needs_pipes && 0==strcasecmp(p->string, string)))
      return p;
    }
  }
  p = (symbol_t *)malloc(sizeof(symbol_t));
  p->string = s = strdup(string);
  p->needs_pipes = needs_pipes;
  p->next = symbols;
  symbols = p;
  return p;
}

int total_symbol_size() {
  symbol_t *s;
  int total = 0;
  for (s=symbols; s; s=s->next) {
    total += strlen(s->string) + 1;
  }
  return total;
}

