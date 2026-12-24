#include "panic.h"
#include "symbol.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

uint8_t __fastcall__ waitkey(void) {
  wait: __asm__("jsr $ffe4");
        __asm__("beq %g", wait);
}

uint32_t __fastcall__ jiffies(void) {
  __asm__("jsr $ffde");
  __asm__("sty sreg");
#ifdef __CX16__
  __asm__("stz sreg+1");
#else
  __asm__("lda #$00");
  __asm__("sta sreg+1");
#endif
}

int main() {
  uint16_t start_free = _heapmaxavail();
  uint32_t start_time;
  uint32_t duration;
  symbol_t *syms[32];
  char *last_str;
  char i, count = 0;

  //symbol_init();
  start_free = _heapmaxavail();
  start_time = jiffies();
  syms[count++] = intern("null?");
  syms[count++] = intern("nil");
  syms[count++] = intern("vpeek");
  syms[count++] = intern("peek");
  syms[count++] = intern("vpoke");
  syms[count++] = intern("poke");
  syms[count++] = intern("#t");
  syms[count++] = intern("#f");
  syms[count++] = intern("false");
  syms[count++] = intern("apply");
  syms[count++] = intern("arithmetic-shift");
  syms[count++] = intern("banner");
  syms[count++] = intern("bitwise-and");
  syms[count++] = intern("bitwise-ior");
  syms[count++] = intern("bitwise-xor");
  syms[count++] = intern("bitwise-not");
  syms[count++] = intern("call");
  syms[count++] = intern("car");
  syms[count++] = intern("cdr");
  syms[count++] = intern("char->integer");
  syms[count++] = intern("clear");
  syms[count++] = intern("color");
  syms[count++] = intern("cons");
  syms[count++] = intern("exit");
  syms[count++] = intern("free");
  syms[count++] = intern("integer->char");
  syms[count++] = intern("jiffies");
  syms[count++] = intern("length");
  syms[count++] = intern("list");
  syms[count++] = intern("sys");
  syms[count++] = intern("call");
  syms[count++] = intern("total-symbol-size");
  syms[count++] = intern("screen-mode");
  duration = jiffies() - start_time;
  printf("Took %ld jiffies to syms[count++] = intern %d symbols, using %d bytes\n",
         duration, count, start_free - _heapmaxavail());
  start_time = jiffies();
  for (i = 0; i<count; ++i) {
    last_str = symbol_name(syms[i]);
  }
  duration = jiffies() - start_time;
  printf("Took %ld jiffies to look up all symbols\"\n", duration);
  start_time = jiffies();
  for (i=0; i<count; ++i) {
    if (intern(symbol_name(syms[i])) != syms[i]) {
      panic("Symbol for did not intern to itself!");
    }
  }
  duration = jiffies() - start_time;
  printf("Took %ld jiffies re-intern all symbols\n", duration);
}
