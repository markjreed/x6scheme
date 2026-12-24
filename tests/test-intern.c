#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "symbol.h"

int main() {
  char chars[] = "*+-/=";
  char buffer[2];
  char *tests[] = { "vpeek", "vpoke", "peek", "poke", "null?", "nil", 0 };
  uint8_t test;
  symbol_t sym;

  //symbol_init();
  buffer[1] = '\0';
  for (test=0; chars[test]; ++test) {
    buffer[0] = chars[test];
    printf("intern('%c') == %d\n", chars[test], sym=intern(buffer));
    printf("symbol_Name(%d) == \"%s\"\n", sym, symbol_name(sym));
  }
  for (test = 0; tests[test] && tests[test][0]; ++test) {
    printf("intern(\"%s\") == %d\n", tests[test], 
                                     sym=intern(tests[test]));
    printf("symbol_name(%d) == \"%s\"\n", sym, symbol_name(sym));
  }

  return 0;
}
