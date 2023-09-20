/* implement the I/O primitives we need so that we don't bloat our code with
 * stdio
 */
// input/output primitives
#include "nonstdio.h"
#include <cbm.h>

// clear ST since we aren't using the libc routines that do so automatically
void init_io() {
#if defined(__CX16__) || defined(__SIM65C02__)
  __asm__("stz $0287");
#else
  __asm__("lda #$00");
  __asm__("sta $90");
#endif
  __asm__("jsr $ffcc");
}

void chrout(unsigned char ch) { cbm_k_bsout(ch); }

void putstr(unsigned char *s) {
  register char *ptr = s;
  while (*s)
    chrout(*s++);
}

void putln(unsigned char *s) {
  putstr(s);
  chrout('\n');
}

static char _eof = 0;
int getin() {
  char ch;
  if (_eof) {
    _eof = 0;
    return -1;
  }
  ch = cbm_k_getin();
  if (cbm_k_readst() & 0x40) {
    _eof = 1;
  }
  return ch;
}

int chrin() {
  char ch;
  if (_eof) {
    _eof = 0;
    return -1;
  }
  ch = cbm_k_basin();
  if (cbm_k_readst() & 0x40) {
    _eof = 1;
  }
  return ch;
}

char *getline(char *buffer, int size) {
  int ch;
  char i = 0;
  for (ch = chrin(); ch >= '\0' && ch != '\n' && i < size - 1; ch = chrin()) {
    buffer[i++] = ch;
  }

  if (ch < 0 && i == 0) {
    return NULL;
  }

  if (ch == '\n') {
    chrout(ch);
  }
  buffer[i] = '\0';
  return buffer;
}

static void _put_digit(unsigned char digit) {
  if (digit < 10)
    chrout('0' + digit);
  else
    chrout('7' + digit);
}

void putb_hex(unsigned char value, unsigned char with_dollar) {
  if (with_dollar)
    chrout('$');
  _put_digit(value >> 4);
  _put_digit(value & 0xf);
}

void putlong(long value) {
  char buffer[12];
  char neg = 0;
  char p = sizeof(buffer) - 1;
  char digit;
  buffer[p] = '\0';

  if (value == 0) {
    buffer[--p] = '0';
  } else {
    if (value < 0) {
      neg = 1;
      value = -value;
    }

    while (value > 0) {
      digit = value % 10;
      value /= 10;
      buffer[--p] = digit + '0';
    }

    if (neg) {
      buffer[--p] = '-';
    }
  }
  putstr(buffer + p);
}
