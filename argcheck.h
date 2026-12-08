#ifndef __ARGCHECK_H__
#define __ARGCHECK_H__ 1
#include "types.h"

/*
 * Declarative argument checking for builtins.
 *
 * check_args(args, spec) validates an evaluated argument list against a
 * compact spec string, setting _eval_error and returning 0 on mismatch,
 * or returning 1 on success. This replaces the repetitive nilp()/type
 * checks hand-written in every builtin.
 *
 * Spec grammar (one directive per character, left to right):
 *   'i'  required argument, must be an integer      (nt_integer)
 *   'n'  required argument, an integer or a float   (a number)
 *   'u'  an unsigned 16-bit value, such as an address: an integer, or a
 *        whole float -32768..65535 (stored as the same 16 bits)
 * 'i' and 'u' also accept a float with a whole value in range, which is
 * replaced in the argument list by the integer.
 *   's'  required argument, must be a symbol         (nt_symbol)
 *   'p'  required argument, must be a pair/list      (nt_pair)
 *   'a'  required argument, any type
 *   '?'  makes the FOLLOWING type char optional (0 or 1 of it)
 *   '*'  makes the FOLLOWING type char a variadic rest (0 or more)
 *
 * The '?' and '*' modifiers, if used, must come after all required args.
 * Examples:
 *   "i"     exactly one integer                 (bitwise-not, chr)
 *   "ii"    exactly two integers                (poke, arithmetic-shift)
 *   "i?i"   one or two integers                 (color)
 *   "*i"    zero or more integers               (+, *, <, =, ...)
 *   "i*i"   one or more integers                (-, /)
 *   "p"     exactly one pair                    (length)
 *   ""      no arguments                        (current-jiffy, free)
 *
 * On a count mismatch sets et_arity; on a type mismatch sets et_type.
 */
int check_args(node_t *args, const char *spec);

/* Map a spec type char ('i','s','p','a') to a node type, or -1 for any. */
int spec_type_ok(node_t *node, char t);

#endif
