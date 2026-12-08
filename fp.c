/*
 * Floating point: the accumulator operations of fp.h, and float nodes.
 * On the X16 the operations are calls into the ROM math library through
 * fp_call (fpglue.s); host builds use a C double instead, converted to and
 * from the same 5-byte packed format, and format text with FOUT's rules.
 */
#include "fp.h"
#include "heap.h"
#include "lists.h"

#ifdef __CX16__
extern unsigned char fp_a, fp_x, fp_y;
unsigned char __fastcall__ fp_call(unsigned addr);

/* ROM math library entry points (ROM bank 4). */
#define FOUT   0xfe06   /* FACC to ASCIIZ text at $0100 */
#define NEGOP  0xfe33   /* FACC = -FACC */
#define MOVFM  0xfe63   /* FACC = MEM (A = low, Y = high) */
#define MOVMF  0xfe66   /* MEM = FACC (X = low, Y = high) */
#define ZEROFC 0xfe72   /* FACC = 0 */
#define MUL10  0xfe7b   /* FACC *= 10 */
#define DIV10  0xfe7e   /* FACC /= 10 */
#define FINLOG 0xfe90   /* FACC += (signed char)A */

char fp_zero(void) { return fp_call(ZEROFC); }
char fp_mul10(void) { return fp_call(MUL10); }
char fp_div10(void) { return fp_call(DIV10); }
char fp_negate(void) { return fp_call(NEGOP); }
char fp_add_small(signed char d) {
  fp_a = (unsigned char)d;
  return fp_call(FINLOG);
}
char fp_load(const unsigned char *mem) {
  fp_a = (unsigned char)(unsigned)mem;
  fp_y = (unsigned char)((unsigned)mem >> 8);
  return fp_call(MOVFM);
}
char fp_store(unsigned char *mem) {
  fp_x = (unsigned char)(unsigned)mem;
  fp_y = (unsigned char)((unsigned)mem >> 8);
  return fp_call(MOVMF);
}
const char *fp_text(void) {
  const char *text = (const char *)0x100;   /* where FOUT puts it */
  fp_call(FOUT);
  return *text == ' ' ? text + 1 : text;    /* the sign position */
}

#else  /* host stand-in */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static double facc;
#define FP_MAX 1.70141183460469229e38   /* largest packed value */
#define FP_MIN 2.93873587705571877e-39  /* smallest nonzero one */
static char fp_check(void) {
  if (fabs(facc) > FP_MAX)
    return 1;                           /* the ROM's overflow error */
  if (fabs(facc) < FP_MIN)
    facc = 0;                           /* the ROM underflows to 0 */
  return 0;
}
char fp_zero(void) { facc = 0; return 0; }
char fp_mul10(void) { facc *= 10; return fp_check(); }
char fp_div10(void) { facc /= 10; return fp_check(); }
char fp_negate(void) { facc = -facc; return 0; }
char fp_add_small(signed char d) { facc += d; return fp_check(); }
/* packed: exponent byte (bias 128, 0 means zero), then the mantissa
   0.1xxx... in binary, most significant byte first, its leading 1 bit
   replaced by the sign */
char fp_store(unsigned char *mem) {
  int e;
  double m;
  unsigned long long mant;
  memset(mem, 0, FP_SIZE);
  if (facc == 0)
    return 0;
  m = frexp(fabs(facc), &e);            /* 0.5 <= m < 1 */
  mant = (unsigned long long)llround(m * 4294967296.0);
  if (mant >> 32) {                     /* rounded up to 1.0 */
    mant >>= 1;
    ++e;
  }
  if (e + 128 > 255)
    return 1;
  if (e + 128 < 1)
    return 0;                           /* underflow: zero */
  mem[0] = (unsigned char)(e + 128);
  mem[1] = (unsigned char)(((mant >> 24) & 0x7f) | (facc < 0 ? 0x80 : 0));
  mem[2] = (unsigned char)(mant >> 16);
  mem[3] = (unsigned char)(mant >> 8);
  mem[4] = (unsigned char)mant;
  return 0;
}
char fp_load(const unsigned char *mem) {
  unsigned long mant;
  if (mem[0] == 0) {
    facc = 0;
    return 0;
  }
  mant = ((unsigned long)(mem[1] | 0x80) << 24) | ((unsigned long)mem[2] << 16) |
         ((unsigned long)mem[3] << 8) | mem[4];
  facc = ldexp((double)mant, mem[0] - 128 - 32);
  if (mem[1] & 0x80)
    facc = -facc;
  return 0;
}
/* FOUT's format: 9 significant digits without trailing zeros; plain
   notation for 0.01 <= |x| < 1e9 with no leading 0 before the point
   (".5"), otherwise d.ddddddddE+nn; "-" for negatives. */
const char *fp_text(void) {
  static char out[24];
  char digits[16], *o = out, *e;
  int exp10, n, i;
  if (facc == 0)
    return "0";
  snprintf(digits, sizeof digits, "%.8e", fabs(facc));  /* d.ddddddddeXX */
  exp10 = atoi(strchr(digits, 'e') + 1);
  memmove(digits + 1, digits + 2, 8);   /* drop the '.': 9 digits */
  digits[9] = '\0';
  for (n = 9; n > 1 && digits[n - 1] == '0'; --n)
    digits[n - 1] = '\0';               /* trailing zeros */
  if (facc < 0)
    *o++ = '-';
  if (exp10 >= -2 && exp10 < 9) {
    if (exp10 < 0) {
      *o++ = '.';
      for (i = -1; i > exp10; --i)
        *o++ = '0';
      for (i = 0; i < n; ++i)
        *o++ = digits[i];
    } else {
      for (i = 0; i <= exp10 || i < n; ++i) {
        if (i == exp10 + 1)
          *o++ = '.';
        *o++ = i < n ? digits[i] : '0';
      }
    }
  } else {
    *o++ = digits[0];
    if (n > 1) {
      *o++ = '.';
      for (i = 1; i < n; ++i)
        *o++ = digits[i];
    }
    e = o;
    sprintf(e, "E%c%02d", exp10 < 0 ? '-' : '+', exp10 < 0 ? -exp10 : exp10);
    return out;
  }
  *o = '\0';
  return out;
}
#endif

/*
 * Float nodes. The nt_float node holds the extension pointer and bytes
 * 0-1 (exponent, mantissa high byte with the sign); the nt_floatext node
 * holds bytes 2-4. The extension is allocated first and rooted while the
 * float node is allocated.
 */
node_t *make_float_node(void) {
  unsigned char m[FP_SIZE];
  node_t *ext, *f;
  fp_store(m);
  ext = make_node(nt_floatext);
  ext->value.b[0] = m[2];
  ext->value.b[1] = m[3];
  ext->value.b[2] = m[4];
  gc_push_root(ext);
  f = make_node(nt_float);
  gc_pop_root();
  f->value.fl.ext = ext;
  f->value.fl.b[0] = m[0];
  f->value.fl.b[1] = m[1];
  return f;
}
void float_bytes(node_t *f, unsigned char *mem) {
  mem[0] = f->value.fl.b[0];
  mem[1] = f->value.fl.b[1];
  mem[2] = f->value.fl.ext->value.b[0];
  mem[3] = f->value.fl.ext->value.b[1];
  mem[4] = f->value.fl.ext->value.b[2];
}
