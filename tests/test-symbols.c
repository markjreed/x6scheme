#include <stdio.h>
#include "symbol.h"
void chomp(char *p) {
  while (*p) 
    p++;
  if (*--p == '\n')
    *p = '\0';
}

int main() {
  static char buffer[81];
  symbol_t *sym;

  while (1) {
    printf("Enter a string:");
    fgets(buffer, 80, stdin);
    chomp(buffer);
    sym = intern(buffer);
    printf("Symbol: %s (%lx)\n", sym->string, (long)sym);
  }
  return 0;
}
