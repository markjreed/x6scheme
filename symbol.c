#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "types.h"

/* maintain the list of interned symbols */
symbol_t *globals = (symbol_t *)0;

symbol_t *intern(const char *string) {
  symbol_t *p;
  char *s;
  for (p=globals; p; p=p->next) {
    if (0 == strcasecmp(p->string, string)) {
      return p;
    }
  }
  p = (symbol_t *)malloc(sizeof(symbol_t));
  p->string = s = strdup(string);
  while (*s) {
    *s = tolower(*s);
    s++;
  }
  p->value = NULL;

  p->next = globals;
  globals = p;
  return p;
}
