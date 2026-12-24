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
char fp_abs(void);                        /* FACC = |FACC| */
char fp_load(const unsigned char *mem);   /* FACC = MEM */
char fp_store(unsigned char *mem);        /* MEM = FACC */
const char *fp_text(void);                /* FACC as text, as FOUT writes it
                                             (without the sign space) */
char fp_from_int(integer_t v);            /* FACC = v */
char fp_from_u24(unsigned char hi, unsigned char mid, unsigned char lo);
                                          /* FACC = an unsigned 24-bit value */
/* FACC = MEM op FACC, op one of these (the order is the ROM's: MEM - FACC,
   MEM / FACC) */
#define FP_ADD 0
#define FP_SUB 1
#define FP_MUL 2
#define FP_DIV 3
char fp_op(char op, const unsigned char *mem);
signed char fp_compare(const unsigned char *mem);  /* sign of FACC - MEM */
/* FACC = f(FACC), f one of these; nonzero if it failed (the ROM's "illegal
   quantity": a square root of a negative number, the log of zero or less;
   or overflow). FP_INT is the floor. */
#define FP_INT 0
#define FP_SQR 1
#define FP_EXP 2
#define FP_LOG 3
#define FP_SIN 4
#define FP_COS 5
#define FP_TAN 6
#define FP_ATN 7
char fp_func(char f);
char fp_load_node(node_t *n);             /* FACC = an integer or float node */
node_t *make_float_node(void);            /* a new float node holding FACC */
void float_bytes(node_t *f, unsigned char *mem);  /* MEM = the node's value */
char fp_coerce_int(node_t *cell, char wide); /* float in a list cell -> integer, or an error */
#endif
