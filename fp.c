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
#define GIVAYF 0xfe03   /* FACC = signed word (A = high, Y = low) */
#define FOUT   0xfe06   /* FACC to ASCIIZ text at $0100 */
#define FSUB   0xfe12   /* FACC = MEM - FACC (A = low, Y = high) */
#define FADD   0xfe18   /* FACC = MEM + FACC */
#define FMULT  0xfe1e   /* FACC = MEM * FACC */
#define FDIV   0xfe24   /* FACC = MEM / FACC */
#define FCOMP  0xfe54   /* A = sign of FACC - MEM (0, 1 or $FF) */
#define ABS    0xfe4e   /* FACC = |FACC| */
#define NEGOP  0xfe33   /* FACC = -FACC */
#define MOVFM  0xfe63   /* FACC = MEM (A = low, Y = high) */
#define MOVMF  0xfe66   /* MEM = FACC (X = low, Y = high) */
#define ZEROFC 0xfe72   /* FACC = 0 */
#define MUL10  0xfe7b   /* FACC *= 10 */
#define DIV10  0xfe7e   /* FACC /= 10 */
#define FINLOG 0xfe90   /* FACC += (signed char)A */
#define LOG    0xfe2a   /* FACC = natural log of FACC */
#define INT    0xfe2d   /* FACC = floor of FACC */
#define SQR    0xfe30   /* FACC = square root of FACC */
#define EXP    0xfe3c
#define COS    0xfe3f
#define SIN    0xfe42
#define TAN    0xfe45
#define ATN    0xfe48

char fp_zero(void) { return fp_call(ZEROFC); }
char fp_mul10(void) { return fp_call(MUL10); }
char fp_div10(void) { return fp_call(DIV10); }
char fp_negate(void) { return fp_call(NEGOP); }
char fp_abs(void) { return fp_call(ABS); }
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
char fp_from_int(integer_t v) {
  fp_a = (unsigned char)((uint16_t)v >> 8);
  fp_y = (unsigned char)v;
  return fp_call(GIVAYF);
}
static const unsigned fp_ops[] = { FADD, FSUB, FMULT, FDIV };
char fp_op(char op, const unsigned char *mem) {
  fp_a = (unsigned char)(unsigned)mem;
  fp_y = (unsigned char)((unsigned)mem >> 8);
  return fp_call(fp_ops[(int)op]);
}
static const unsigned fp_funcs[] = { INT, SQR, EXP, LOG, SIN, COS, TAN, ATN };
char fp_func(char f) { return fp_call(fp_funcs[(int)f]); }
signed char fp_compare(const unsigned char *mem) {
  fp_a = (unsigned char)(unsigned)mem;
  fp_y = (unsigned char)((unsigned)mem >> 8);
  fp_call(FCOMP);
  return (signed char)fp_a;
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
char fp_abs(void) { facc = fabs(facc); return 0; }
char fp_add_small(signed char d) { facc += d; return fp_check(); }
char fp_from_int(integer_t v) { facc = v; return 0; }
static double mem_value(const unsigned char *mem) {
  double save = facc, v;
  fp_load(mem);
  v = facc;
  facc = save;
  return v;
}
char fp_op(char op, const unsigned char *mem) {
  double m = mem_value(mem);
  switch (op) {
  case FP_ADD: facc = m + facc; break;
  case FP_SUB: facc = m - facc; break;
  case FP_MUL: facc = m * facc; break;
  default:
    if (facc == 0)
      return 1;                         /* the ROM's division by zero */
    facc = m / facc;
  }
  return fp_check();
}
signed char fp_compare(const unsigned char *mem) {
  double m = mem_value(mem);
  return facc < m ? -1 : facc > m;
}
char fp_func(char f) {
  switch (f) {
  case FP_INT: facc = floor(facc); return 0;
  case FP_SQR: if (facc < 0) return 1; facc = sqrt(facc); return 0;
  case FP_EXP: facc = exp(facc); return fp_check();
  case FP_LOG: if (facc <= 0) return 1; facc = log(facc); return 0;
  case FP_SIN: facc = sin(facc); return 0;
  case FP_COS: facc = cos(facc); return 0;
  case FP_TAN: facc = tan(facc); return fp_check();
  default:     facc = atan(facc); return 0;
  }
}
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
/* FACC = the unsigned 24-bit value hi:mid:lo, packed by hand (shift until
   the top bit is set; the shift count gives the exponent), so no 32-bit C
   arithmetic is needed. Exact: 24 bits fit the 32-bit mantissa. */
char fp_from_u24(unsigned char hi, unsigned char mid, unsigned char lo) {
  unsigned char m[FP_SIZE];
  unsigned char e = 24;
  if (!(hi | mid | lo))
    return fp_zero();
  while (!(hi & 0x80)) {                 /* normalize */
    hi = (unsigned char)((hi << 1) | (mid >> 7));
    mid = (unsigned char)((mid << 1) | (lo >> 7));
    lo = (unsigned char)(lo << 1);
    --e;
  }
  m[0] = (unsigned char)(128 + e);       /* the exponent, bias 128 */
  m[1] = hi & 0x7F;                      /* the leading 1 becomes the sign: + */
  m[2] = mid;
  m[3] = lo;
  m[4] = 0;
  return fp_load(m);
}
/* FACC = n, an integer or a float */
char fp_load_node(node_t *n) {
  unsigned char m[FP_SIZE];
  if (n->type == nt_integer)
    return fp_from_int(n->value.integer);
  float_bytes(n, m);
  return fp_load(m);
}
/* The argument in this list cell is a float. If its value is whole and
   fits, replace it with that integer (et_ok), so builtins that read
   integers accept it; a fraction is et_type, a whole value too big for the
   range et_range. Fits means -32768..32767, or with wide set -32768..65535
   (an unsigned 16-bit value such as an address; 32768..65535 are stored
   as the same 16 bits, as hex literals are). The packed format gives the
   value without the ROM: exponent byte e (bias 128) means e - 128 integer
   bits, all in the two high mantissa bytes when e <= 144; the bits
   shifted out, and the two low mantissa bytes, must be 0. */
char fp_coerce_int(node_t *cell, char wide) {
  unsigned char m[FP_SIZE];
  uint16_t v = 0;
  float_bytes(car(cell), m);
  if (m[0]) {
    if (m[0] > 144)
      return et_range;             /* 65536 or more in size */
    if (m[0] < 129 || m[3] || m[4])
      return et_type;              /* a fraction */
    v = ((uint16_t)(m[1] | 0x80) << 8) | m[2];
    for (; m[0] < 144; ++m[0], v >>= 1)
      if (v & 1)
        return et_type;            /* a fraction */
    if (m[1] & 0x80) {             /* negative */
      if (v > 0x8000u)
        return et_range;
      v = 0u - v;
    } else if (v > 0x7FFFu && !wide) {
      return et_range;
    }
  }
  car(cell) = make_integer_node((integer_t)v);
  gc_wb(cell);
  return et_ok;
}
void float_bytes(node_t *f, unsigned char *mem) {
  mem[0] = f->value.fl.b[0];
  mem[1] = f->value.fl.b[1];
  mem[2] = f->value.fl.ext->value.b[0];
  mem[3] = f->value.fl.ext->value.b[1];
  mem[4] = f->value.fl.ext->value.b[2];
}
