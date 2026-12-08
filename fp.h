#ifndef __FP_H__
#define __FP_H__ 1
#include "types.h"
/*
 * Floating point: the X16 ROM math library's floating-point accumulator
 * (FACC), and float nodes holding its 5-byte packed values. On the X16 the
 * operations call the ROM (fpglue.s); in host builds they work on a C
 * double with the same packed format, so the tests exercise the same code.
 *
 * The operations that can fail return nonzero if they did (overflow or
 * division by zero); the caller reports "Value out of range".
 */
#define FP_SIZE 5                         /* bytes in a packed float */
char fp_zero(void);                       /* FACC = 0 */
char fp_mul10(void);                      /* FACC *= 10 */
char fp_div10(void);                      /* FACC /= 10 */
char fp_add_small(signed char d);         /* FACC += d */
char fp_negate(void);                     /* FACC = -FACC */
char fp_load(const unsigned char *mem);   /* FACC = MEM */
char fp_store(unsigned char *mem);        /* MEM = FACC */
const char *fp_text(void);                /* FACC as text, as FOUT writes it
                                             (without the sign space) */
node_t *make_float_node(void);            /* a new float node holding FACC */
void float_bytes(node_t *f, unsigned char *mem);  /* MEM = the node's value */
#endif
