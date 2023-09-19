#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "types.h"

/* maintain the list of interned symbols */
static symbol_t *symbols = (symbol_t *)0;

symbol_t *intern(const char *string) {
  symbol_t *p;
  char *s;
  for (p=symbols; p; p=p->next) {
    if (0 == strcasecmp(p->string, string)) {
      return p;
    }
  }
  //putchar('$');
  p = (symbol_t *)malloc(sizeof(symbol_t));
  p->string = s = strdup(string);
  while (*s) {
    *s = tolower(*s);
    s++;
  }

  p->next = symbols;
  symbols = p;
  //printf("Interned %s as %x\n", string, p);
  return p;
}
