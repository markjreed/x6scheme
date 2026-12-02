/*
 * Character encoding. x6scheme runs the X16 in ISO-8859-15 mode (init_io()
 * sends $0F at startup), where the keyboard returns ASCII/ISO codes and the
 * screen displays them. So C character and string literals must be ASCII
 * too, not cc65's default PETSCII translation for the cx16 target, or the
 * reader's '|', '`', '\\' and the prelude text wouldn't match typed input.
 *
 * Exception: '\n' stays CR ($0D). The KERNAL ends input lines with CR and
 * moves to a new line on CR, in ISO mode as in PETSCII mode.
 *
 * #pragma charmap is per translation unit, so every .c file must include
 * this before any literal. types.h and nonstdio.h include it; a .c file
 * that includes neither must include it directly.
 *
 * Note: cc65's <ctype.h> functions for this target assume PETSCII, so the
 * code uses its own ASCII tests instead (see read.c and symbol.c).
 */
#ifdef __CC65__
#include <ascii_charmap.h>
#pragma charmap (0x0A, 0x0D)
#endif
