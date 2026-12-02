/* implement the I/O primitives we need so that we don't bloat our code with
 * stdio
 */
#include "nonstdio.h"
#include <cbm.h>
#include <stdlib.h>

/* Clear the KERNAL status byte ST. It keeps its last value (e.g. EOF after
   LOAD or after reading a file), and chrin() would treat a stale EOF bit
   as the end of keyboard input. */
void clear_status(void) {
#if defined(__CX16__) || defined(__SIM65C02__)
  __asm__("stz $0287");
#else
  __asm__("lda #$00");
  __asm__("sta $90");
#endif
}

// clear ST since we aren't using the libc routines that do so automatically
void init_io() {
  clear_status();
  __asm__("jsr $ffcc");
#if defined(__CX16__)
  /* Switch the screen editor to ISO-8859-15 mode, so the keyboard returns
     ASCII and the screen shows it (see charset.h). Called directly rather
     than through chrout, which may not be initialized yet. */
  cbm_k_bsout(0x0F);
#endif
}

/* 1 when the last character output ended a line (or cleared the screen),
   so the cursor is at column 0. Typed input is echoed by the KERNAL, not
   through chrout, but getline() outputs the newline that ends it. */
static char at_line_start = 1;

void chrout(unsigned char ch) {
  cbm_k_bsout(ch);
  if (ch == '\n' || ch == 147)            /* CR, clear screen */
    at_line_start = 1;
  else if ((ch >= 0x20 && ch < 0x7F) || ch >= 0xA0)
    at_line_start = 0;                    /* printable: cursor moved */
  /* other control codes (colors, verbatim prefix, ...) leave it alone */
}

/* Start a new line unless the cursor is already at the start of one. */
void fresh_line(void) {
  if (!at_line_start)
    chrout('\n');
}

void putstr(char *s) {
  while (*s)
    chrout(*s++);
}

void putln(char *s) {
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
