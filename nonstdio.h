/* Non-stdio I/O primitives to avoid pulling in the full stdio library. */
#include "charset.h"   /* outside the guard: the charmap is per .c file */
#ifndef _NONSTDIO_H_
#define _NONSTDIO_H_ 1
#include <stdint.h>

void init_io(void);
void clear_status(void);  /* reset the KERNAL status byte ST */
void chrout(unsigned char ch);
void putstr(char *s);
void putln(char *s);
void fresh_line(void);  /* newline unless already at column 0 */
int getin(void);
int chrin(void);
char *getline(char *buffer, int size);   /* size <= 256 */
extern char getline_too_long;   /* the last line didn't fit and was cut */
void putb_hex(unsigned char val, unsigned char with_dollar);
void putint(int value);
char *int_to_text(int value, char *buf);  /* buf >= 7 bytes; returns start */

#ifndef NULL
#define NULL 0
#endif

#endif
