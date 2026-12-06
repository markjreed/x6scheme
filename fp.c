/*
 * Floating point, phase 1 PROTOTYPE: calls into the X16 ROM math library
 * through fp_call (fpglue.s). Only a test builtin for now:
 *   (fp-test op a b)  op 0..3 = + - * /, a and b integers
 * returns the result as FOUT text (a symbol), or "Value out of range" if
 * the library raised an error.
 */
#include "argcheck.h"
#include "eval.h"
#include "lists.h"
#include "types.h"
#ifdef __CX16__
extern unsigned char fp_a, fp_x, fp_y;
unsigned char __fastcall__ fp_call(unsigned addr);

#define GIVAYF 0xfe03   /* FACC = signed word (A = high, Y = low) */
#define FOUT   0xfe06   /* FACC to text at $0100 */
#define FSUB   0xfe12   /* FACC = MEM - FACC (A/Y = MEM) */
#define FADD   0xfe18   /* FACC = MEM + FACC */
#define FMULT  0xfe1e   /* FACC = MEM * FACC */
#define FDIV   0xfe24   /* FACC = MEM / FACC */
#define MOVMF  0xfe66   /* MEM = FACC (X = low, Y = high) */

static unsigned char mem[5];   /* one packed float */
static const unsigned ops[] = { FADD, FSUB, FMULT, FDIV };

/* FACC = v */
static unsigned char int_to_fac(integer_t v) {
  fp_a = (unsigned char)((uint16_t)v >> 8);
  fp_y = (unsigned char)v;
  return fp_call(GIVAYF);
}

node_t *builtin_fp_test(node_t *args) {
  integer_t op;
  char *text = (char *)0x100;
  if (!check_args(args, "iii"))
    return NULL;
  op = car(args)->value.integer;
  if (op < 0 || op > 3) {
    _eval_error = et_range;
    return NULL;
  }
  /* mem = a; FACC = b; FACC = mem op FACC */
  if (int_to_fac(cadr(args)->value.integer))
    goto fail;
  fp_x = (unsigned char)(unsigned)mem;
  fp_y = (unsigned char)((unsigned)mem >> 8);
  if (fp_call(MOVMF))
    goto fail;
  if (int_to_fac(caddr(args)->value.integer))
    goto fail;
  fp_a = (unsigned char)(unsigned)mem;
  fp_y = (unsigned char)((unsigned)mem >> 8);
  if (fp_call(ops[op]))
    goto fail;
  if (fp_call(FOUT))
    goto fail;
  if (*text == ' ')
    ++text;                      /* FOUT leaves a space for the sign */
  return make_symbol_node(text);
fail:
  _eval_error = et_range;
  return NULL;
}
#endif
