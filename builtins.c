#include "environment.h"
#include "eval.h"
#include "fp.h"
#include "numbers.h"
#include "heap.h"
#include "argcheck.h"
#include "lists.h"
#include "nonstdio.h"
#include "read.h"
#include "symbol.h"
#include "types.h"
#if defined(__CX16__)
#include <cbm.h>   /* cbm_k_getin */
#include <cx16.h>
#endif
#include <6502.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifdef DEBUG
#include <stdio.h>
#endif

/* KERNAL color control codes, indexed by color number 0-15. */
node_t *true;

node_t *builtin_asc(node_t *args) {
  if (!check_args(args, "s"))
    return NULL;
  return make_integer_node(sym_name(car(args))[0]);
}

/* (symbol-length sym): the number of characters in sym's name, without
   building the list explode would. (symbol-length '||) is 0. */
node_t *builtin_symbol_length(node_t *args) {
  if (!check_args(args, "s"))
    return NULL;
  return make_integer_node((integer_t)strlen(sym_name(car(args))));
}

/* The one-character symbol that stands for character code c. */
static node_t *char_symbol(char c) {
  char buffer[2];
  buffer[0] = c;
  buffer[1] = '\0';
  return make_symbol_node(buffer);
}
node_t *builtin_chr(node_t *args) {
  if (!check_args(args, "i"))
    return NULL;
  return char_symbol((char)car(args)->value.integer);
}
/* (read-char): wait for a key and return it as a character (a one-character
   symbol, as integer->char makes), without echoing it: a keypress, for
   menus and games, not a line-buffered read. RETURN is (integer->char 13). */
node_t *builtin_read_char(node_t *args) {
  unsigned char c;
  if (!check_args(args, ""))
    return NULL;
  while (!(c = cbm_k_getin()))
    ;
  return char_symbol((char)c);
}
/* (read-line): read a line with the screen editor's editing, as the REPL
   does, and return it as a list of characters (there are no strings; a
   list is freed by the GC when unused, where a symbol would stay forever;
   implode-symbol makes one if wanted). An empty line is nil. The screen
   editor drops trailing spaces and returns a blank line as one space, so
   that is nil too. The buffer is
   borrowed from free main RAM for the call, as load's is. Keep lines under
   80 characters: the screen editor returns a line that wraps onto a second
   screen row as just its last row (the REPL has the same limit), and the
   buffer cuts anything past READ_LINE_MAX - 1 characters. */
#define READ_LINE_MAX 81
node_t *builtin_read_line(node_t *args) {
  char *buf;
  unsigned char n, mark;
  node_t *acc = nil;
  if (!check_args(args, ""))
    return NULL;
  if (!(buf = mem_take_top(READ_LINE_MAX))) {
    _eval_error = et_range;
    return NULL;
  }
  if (getline(buf, READ_LINE_MAX)) {
    n = (unsigned char)strlen(buf);
    if (n == 1 && buf[0] == ' ')
      n = 0;                         /* the screen editor's blank line */
    mark = gc_root_mark();
    gc_push_root(acc);
    while (n) {                      /* from the end, so no reverse */
      acc = cons(char_symbol(buf[--n]), acc);
      gc_set_root(mark, acc);
    }
    gc_root_reset(mark);
  }
  mem_give_top(buf, READ_LINE_MAX);
  return acc;
}

/* (read): read one datum typed at the keyboard and return it: a number, a
   symbol, a list, a quoted form. The line is read as read-line reads it
   (same screen editor, same borrowed buffer, so at most 79 characters: more
   is "Value out of range"; see read-line about lines of 80 or more
   characters); a blank line is skipped, and anything after the datum on
   its line is dropped. The datum must be complete on its line: an
   unfinished list is a "Syntax error" (the REPL takes continuation lines,
   this doesn't, to save main RAM). Bad input is the reader's error. At the
   end of input, which a keyboard doesn't have, it returns the unspecified
   value. The reader keeps its state in statics and this runs in the middle
   of the REPL's own parse, so that is saved and restored, as load does. */
node_t *builtin_read(node_t *args) {
  char *buf;
  node_t *result = unspecified;
  parser_state_t saved;
  if (!check_args(args, ""))
    return NULL;
  if (!(buf = mem_take_top(READ_LINE_MAX))) {
    _eval_error = et_range;
    return NULL;
  }
  parser_save(&saved);
  while (getline(buf, READ_LINE_MAX)) {
    init_parser(buf);
    result = read_node();
    if (result || parse_error() != et_ok || getline_too_long)
      break;
    result = unspecified;                   /* blank line: read another */
  }
  if (!result)                              /* a datum can't be NULL */
    _eval_error = getline_too_long ? et_range :
                  parse_error() == et_incomplete ? et_syntax : parse_error();
  parser_restore(&saved);
  mem_give_top(buf, READ_LINE_MAX);
  return result;
}

node_t *builtin_chrout(node_t *args) {
  integer_t ch;
  if (!check_args(args, "i"))
    return NULL;
  ch = car(args)->value.integer;
  if (ch < -128 || ch > 255) {
    _eval_error = et_range;
    return NULL;
  }
  chrout(ch);
  return unspecified;
}

/* (display x) prints x for humans: symbols as their raw names, with no
   |...| quoting and no newline. */
node_t *builtin_display(node_t *args) {
  if (!check_args(args, "a"))
    return NULL;
  display_node(car(args));
  return unspecified;
}

/* (newline) starts a new output line. */
node_t *builtin_newline(node_t *args) {
  if (!check_args(args, ""))
    return NULL;
  chrout('\n');
  return unspecified;
}

/* (void arg...) returns the unspecified value, which the REPL doesn't
   print. Its arguments are evaluated as usual (it's an ordinary function)
   and discarded, so (void (set! x 5)) runs for effect quietly. */
node_t *builtin_void(node_t *args) {
  (void)args;
  return unspecified;
}

#ifndef X6_VERSION
#define X6_VERSION "unknown"
#endif

/* (version) => the version as a symbol, e.g. |0.11.1| (or with a git
   suffix such as |0.11.1-2-gabc1234-dirty| for an untagged build). */
node_t *builtin_version(node_t *args) {
  if (!check_args(args, ""))   /* no arguments */
    return NULL;
  return make_symbol_node(X6_VERSION);
}

/* (gensym) => a fresh uninterned symbol, for macro temporaries. */
node_t *builtin_gensym(node_t *args) {
  if (!check_args(args, ""))   /* no arguments */
    return NULL;
  return symbol_node(gensym());
}

/*
 * Lisp 1.5-style explode / implode. As elsewhere in this interpreter, a
 * "character" is a one-character symbol (see integer->char, char->integer).
 */
#define IMPLODE_MAX 128
/* static: large auto arrays misbehave under some cc65 builds */
static char atom_text[IMPLODE_MAX];

/* The text of a number, as display prints it: an integer in decimal, a float
   as the ROM's FOUT writes it (1.5, .5, 1.5E-03, 1.23456789E+09; a whole
   float is just its digits). Written to buf, which must hold 16 characters:
   FOUT's own buffer is the bottom of the hardware stack page, so the text
   is copied out at once. */
static const char *number_text(node_t *n, char *buf) {
  if (n->type == nt_integer)
    return int_to_text(n->value.integer, buf);
  fp_load_node(n);
  return strcpy(buf, fp_text());
}
/* (explode ATOM) => list of one-character symbols making up ATOM's print
   name. A number is exploded by its text, as display prints it:
   (explode 123) gives (|1| |2| |3|), (explode -5) gives (- |5|),
   (explode 1.5) gives (|1| |.| |5|). */
node_t *builtin_explode(node_t *args) {
  const char *text;
  char one[2];
  int i;
  node_t *list = nil;
  node_t *ch, *next;
  if (!check_args(args, "a"))   /* exactly one argument of any type */
    return NULL;
  if (car(args)->type == nt_symbol) {
    text = sym_name(car(args));
  } else if (car(args)->type == nt_integer || car(args)->type == nt_float) {
    text = number_text(car(args), atom_text);
  } else {
    _eval_error = et_type;
    return NULL;
  }
  /* Build back to front, rooting the partial list and the new symbol node
     across each allocation so an emergency GC can't sweep them. */
  for (i = (int)strlen(text) - 1; i >= 0; --i) {
    one[0] = text[i];
    one[1] = '\0';
    gc_push_root(list);
    ch = make_symbol_node(one);
    gc_push_root(ch);
    next = cons(ch, list);
    gc_pop_root();
    gc_pop_root();
    list = next;
  }
  return list;
}

/* Concatenate the names of the list's elements into atom_text: symbols
   (of any length) by name, numbers by their text. Returns the
   length, or -1 with _eval_error set (et_type for a non-list or another
   kind of element, et_range past IMPLODE_MAX-1 characters). */
static int join_names(node_t *p);

static int implode_text(node_t *args) {
  if (!check_args(args, "p"))   /* one list (nil accepted) */
    return -1;
  if (!listp(car(args))) {
    _eval_error = et_type;
    return -1;
  }
  return join_names(car(args));
}

/* The loop behind implode_text, for a list already known to be proper
   (symbol-append passes its argument list straight in). */
static int join_names(node_t *p) {
  node_t *e;
  const char *s;
  char num[16];
  int len = 0, n;
  for (; !nilp(p); p = cdr(p)) {
    e = car(p);
    if (e->type == nt_symbol) {
      s = sym_name(e);
    } else if (e->type == nt_integer || e->type == nt_float) {
      s = number_text(e, num);
    } else {
      _eval_error = et_type;
      return -1;
    }
    n = (int)strlen(s);
    if (len + n >= IMPLODE_MAX) {
      _eval_error = et_range;
      return -1;
    }
    memcpy(atom_text + len, s, n);
    len += n;
  }
  atom_text[len] = '\0';
  return len;
}

/* (implode-symbol LIST) => the symbol whose name is the concatenation of
   the elements' names, even if it looks like a number: the result of
   (implode-symbol '(9 9 9 9 9)) is the symbol |99999|. An empty list gives
   the empty-named symbol ||. */
node_t *builtin_implode_symbol(node_t *args) {
  if (implode_text(args) < 0)
    return NULL;
  return make_symbol_node(atom_text);
}

/* (symbol-append sym ...): the symbol whose name joins the arguments'
   names, like R7RS string-append; numbers count by their text, as
   in implode-symbol. (symbol-append) is the empty-named symbol ||. */
node_t *builtin_symbol_append(node_t *args) {
  if (join_names(args) < 0)
    return NULL;
  return make_symbol_node(atom_text);
}

/* (subsymbol sym start [end]): the symbol named by characters start up to
   (not including) end of sym's name, like R7RS substring; end defaults to
   the length. Needs 0 <= start <= end <= length, else "Value out of
   range". (subsymbol 'abc 1 1) is ||. */
node_t *builtin_subsymbol(node_t *args) {
  const char *name;
  uint16_t len, start, end;
  if (!check_args(args, "si?i"))
    return NULL;
  name = sym_name(car(args));
  len = strlen(name);   /* < IMPLODE_MAX: the reader, implode and
                           symbol-append all limit names to 127 chars */
  /* As unsigned, a negative index is huge, so the test below also
     rejects start < 0 and end < 0. */
  args = cdr(args);
  start = car(args)->value.integer;
  args = cdr(args);
  end = nilp(args) ? len : (uint16_t)car(args)->value.integer;
  if (start > end || end > len) {
    _eval_error = et_range;
    return NULL;
  }
  end -= start;
  memcpy(atom_text, name + start, end);
  atom_text[end] = '\0';
  return make_symbol_node(atom_text);
}

/* (implode LIST) => like implode-symbol, but a result that looks like a
   decimal integer ("12", "-7") is returned as that integer, and an empty
   list gives nil. A number outside -32768..32767 is a range error; use
   implode-symbol to get it as a symbol instead. */
node_t *builtin_implode(node_t *args) {
  node_t *p;
  int len, n, i;
  char neg;
  parser_state_t saved;
  if ((len = implode_text(args)) < 0)
    return NULL;
  if (len == 0)
    return nil;
  neg = (atom_text[0] == '-');
  i = neg ? 1 : 0;
  if (i < len) {
    for (n = i; n < len; ++n)
      if (atom_text[n] < '0' || atom_text[n] > '9')
        break;
    if (n == len) {                      /* all digits: an integer */
      /* Parse it with the reader, so the range rules are the same as for
         typed numbers. Implode can run in the middle of the REPL's or
         load's parse, so save and restore the parser around it. */
      parser_save(&saved);
      init_parser(atom_text);
      p = read_decimal();
      parser_restore(&saved);
      if (!p)
        _eval_error = et_range;
      return p;
    }
  }
  return make_symbol_node(atom_text);
}

node_t *builtin_banner(node_t *args) {
  /* Black background, white text: PETSCII 144 (black), then 1 (swap
     foreground and background), then 5 (white). (color) is in textio.scm. */
  chrout(144);
  chrout(1);
  chrout(5);
  chrout(147);
  putln("\nWelcome to Commander X6-Scheme " X6_VERSION ".");
  putln("Type (exit) to reboot to BASIC, (poweroff) to shut down.\n");
  return args;
}

node_t *builtin_exit(node_t *args) {
#if defined(__CX16__)
  __asm__("stz $01");
#endif
  __asm__("jmp ($fffc)");
  return args;
}

node_t *builtin_free(node_t *args) {
  unsigned int total;
  if (!check_args(args, ""))   /* no arguments */
    return NULL;
  /* At most 8 KB of node heap plus a few KB of main RAM for symbols, so
     the total fits in 15 bits; clamp just in case. */
  total = (unsigned int)blocks_available() * sizeof(block_t) + mem_avail();
  return make_integer_node(total > (unsigned int)INTEGER_MAX
                           ? INTEGER_MAX : (integer_t)total);
}

node_t *builtin_car(node_t *args) {
  if (!check_args(args, "p"))   /* one pair (nil accepted) */
    return NULL;
  if (nilp(car(args)))
    return nil;
  return caar(args);
}

node_t *builtin_cdr(node_t *args) {
  if (!check_args(args, "p"))   /* one pair (nil accepted) */
    return NULL;
  if (nilp(car(args)))
    return nil;
  return cdr(car(args));
}

node_t *builtin_cons(node_t *args) {
  if (!check_args(args, "a?a"))   /* one or two args, any type */
    return NULL;
  if (nilp(cdr(args)))
    return cons(car(args), nil);
  return cons(car(args), cadr(args));
}




/*
 * Memory access. Addresses are 16-bit integers treated as unsigned, so
 * $9FB5 (which reads as -24651) and -1 ($FFFF) both work. Byte values may
 * be -128..255; word values are any integer. poke and pokew return the
 * old contents. peekw of a value >= $8000 returns it as a negative number.
 */
#define ADDR(node) ((uint16_t)(node)->value.integer)

/* The byte value of an integer argument (-128..255), or -1 after setting
   et_range. */
static int byte_value(node_t *node) {
  integer_t v = node->value.integer;
  if (v < -128 || v > 255) {
    _eval_error = et_range;
    return -1;
  }
  return (uint8_t)v;
}

node_t *builtin_peek(node_t *args) {
  if (!check_args(args, "u"))   /* one integer (address) */
    return NULL;
  return make_integer_node(*(uint8_t *)ADDR(car(args)));
}

node_t *builtin_peekw(node_t *args) {
  if (!check_args(args, "u"))   /* one integer (address) */
    return NULL;
  return make_integer_node((integer_t)*(uint16_t *)ADDR(car(args)));
}

node_t *builtin_poke(node_t *args) {
  uint8_t *addr;
  uint8_t old;
  int v;
  if (!check_args(args, "ui"))   /* address, value */
    return NULL;
  if ((v = byte_value(cadr(args))) < 0)
    return NULL;
  addr = (uint8_t *)ADDR(car(args));
  old = *addr;
  *addr = (uint8_t)v;
  return make_integer_node(old);
}

node_t *builtin_pokew(node_t *args) {
  uint16_t *addr;
  uint16_t old;
  if (!check_args(args, "uu"))   /* address, value */
    return NULL;
  addr = (uint16_t *)ADDR(car(args));
  old = *addr;
  *addr = (uint16_t)cadr(args)->value.integer;
  return make_integer_node((integer_t)old);
}


uint8_t get_byte(node_t *args) {
  node_t *p = car(args);
  uint8_t value;
  if (p->type != nt_integer) {
    _eval_error = et_type;
    return 0;
  }
  if (p->value.integer < -128 || p->value.integer > 255) {
    _eval_error = et_range;
    return 0;
  }
  value = (uint8_t)p->value.integer;
  _eval_error = et_ok;
  return value;
}

/*
 * (sys addr [a [x [y [flags]]]])
 *
 * Call an arbitrary machine-code address with the CPU registers and flags
 * set from the (optional) arguments, and return a list of the register and
 * flag values on return: (a x y flags).
 *
 * Uses cc65's library routine _sys() (from <6502.h>) instead of a
 * hand-rolled inline-asm trampoline.  _sys handles the calling convention
 * correctly: it preserves the special B/unused status bits, restores a
 * clean flag state afterwards, and is the same mechanism cc65's own runtime
 * uses to call machine-code routines.  The hand-rolled plp/php trampoline
 * was the source of the register/flag corruption on return.
 */
/* Build the list (*a *b *c *d) of byte values, back to front, rooting the
   partial list and each new integer across the allocations. */
static node_t *byte_list(unsigned char *a, unsigned char *b, unsigned char *c,
                         unsigned char *d) {
  unsigned char *vals[4];
  signed char i;
  node_t *list = nil, *num;
  vals[0] = a; vals[1] = b; vals[2] = c; vals[3] = d;
  for (i = 3; i >= 0; --i) {
    gc_push_root(list);
    num = make_integer_node(*vals[i]);
    gc_push_root(num);
    list = cons(num, list);
    gc_pop_root();
    gc_pop_root();
  }
  return list;
}

/* Set r's A, X, Y and flags from the (up to 4) integers in args, 0 for
   any not given. Returns 0 with _eval_error set on a bad or extra value.
   Shared by sys and call. */
static char cpu_regs(node_t *args, struct regs *r) {
  /* struct regs (<6502.h>) starts with the bytes a, x, y, flags in that
     order, so they can be filled by index. */
  unsigned char *b = &r->a;
  char n = 0;
  r->a = r->x = r->y = r->flags = 0;   /* flags 0: interrupts on, no decimal */
  for (; !nilp(args); args = cdr(args)) {
    if (n == 4) {
      _eval_error = et_arity;
      return 0;
    }
    b[(int)n++] = get_byte(args);
    if (_eval_error) return 0;
  }
  return 1;
}
node_t *builtin_sys(node_t *args) {
  struct regs r;
  /* The address, then up to 4 register/flag bytes (range: get_byte). */
  if (!check_args(args, "u*i"))
    return NULL;
  r.pc = ADDR(car(args));
  if (!cpu_regs(cdr(args), &r))
    return NULL;
  _sys(&r);  /* call r.pc with A/X/Y/flags; results written back into r */
  return byte_list(&r.a, &r.x, &r.y, &r.flags);
}
/*
 * (call ADDR [WORDS [A [X [Y [FLAGS]]]]]): store the integers in the list
 * WORDS in the KERNAL's zero-page registers r0, r1, ... (the 16-bit words
 * at 2, 4, 6, ...), then call ADDR with the given A/X/Y/flags (0 if not
 * given; flag bit 0 is the carry). Returns nil: unlike sys it builds no
 * result list, which makes it the cheap way to call the GRAPH routines
 * (graphics.scm). At most 16 words: r15 is at $20-$21, and cc65's own zero
 * page starts at $22.
 */
#define REG_WORDS ((uint16_t *)2)
node_t *builtin_call(node_t *args) {
  struct regs r;
  node_t *w;
  char n = 0;
  if (!check_args(args, "u?p*i"))
    return NULL;
  r.pc = ADDR(car(args));
  args = cdr(args);
  if (!nilp(args)) {
    for (w = car(args); w->type == nt_pair; w = cdr(w)) {
      if (n == 16) {
        _eval_error = et_range;
        return NULL;
      }
      if (car(w)->type != nt_integer) {
        _eval_error = et_type;
        return NULL;
      }
      REG_WORDS[(int)n++] = (uint16_t)car(w)->value.integer;
    }
    args = cdr(args);
  }
  if (!cpu_regs(args, &r))
    return NULL;
  _sys(&r);
  return nil;
}
/* The register (r, r@, r!) and graphics routines (screen, gr,
   frame, rect, ring, oval, line) are in graphics.scm since v0.14.0, built on
   call above. */
node_t *builtin_list(node_t *args) {
  return args;
}

node_t *builtin_length(node_t *args) {
  if (!check_args(args, "p"))   /* one list */
    return NULL;
  return make_integer_node(length(car(args)));
}


/* (symbol? x), (pair? x): one shared type test. */
static node_t *type_is(node_t *args, node_type_t t) {
  if (!check_args(args, "a"))   /* one argument, any type */
    return NULL;
  return car(args)->type == t ? true : nil;
}
node_t *builtin_symbolp(node_t *args) { return type_is(args, nt_symbol); }
node_t *builtin_pairp(node_t *args) { return type_is(args, nt_pair); }
node_t *builtin_nilp(node_t *args) {
  if (!check_args(args, "a"))   /* one argument, any type */
    return NULL;
  return nilp(car(args)) ? true : nil;
}


node_t *builtin_apply(node_t *args) {
  if (!check_args(args, "a?p"))   /* function, optional arg-list */
    return NULL;
  if (nilp(cdr(args)))
    return apply(car(args), nil);
  return apply(car(args), cadr(args));
}

/* (current-jiffy): the 60 Hz clock (KERNAL RDTIM), all 24 bits: an integer
   up to 32767 and a whole float above, as with arithmetic that outgrows 16
   bits (R7RS wants an exact integer; ours stop at 16 bits). The KERNAL's
   counter wraps from 16777215 to 0, about every 3.2 days; it starts at 0
   at power-on. */
static uint16_t jiffies;
static unsigned char jiffies_hi;
node_t *builtin_current_jiffy(node_t *args) {
  if (!check_args(args, ""))   /* no arguments */
    return NULL;
  __asm__("jsr $ffde");          /* RDTIM: A = low, X = middle, Y = high */
  __asm__("sta %v", jiffies);
  __asm__("stx %v+1", jiffies);
  __asm__("sty %v", jiffies_hi);
  if (!jiffies_hi && jiffies <= 0x7FFF)
    return make_integer_node((integer_t)jiffies);
  fp_from_u24(jiffies_hi, (unsigned char)(jiffies >> 8), (unsigned char)jiffies);
  return make_float_node();
}
/* (jiffies-per-second): the clock rate behind current-jiffy (R7RS). */
node_t *builtin_jiffies_per_second(node_t *args) {
  if (!check_args(args, ""))   /* no arguments */
    return NULL;
  return make_integer_node(60);
}
/* Bitwise fold modes for the shared reducer. */
#define BIT_AND 0
#define BIT_IOR 1
#define BIT_XOR 2

/* Shared variadic bitwise reducer for and/ior/xor. */
static node_t *bitwise(node_t *args, char mode) {
  node_t *p;
  integer_t r;
  if (!check_args(args, "*i"))   /* zero or more integers */
    return NULL;
  /* Accumulate in a local, not in a result node: make_integer_node shares
     one static node for each small value, so nodes must not be changed. */
  r = mode == BIT_AND ? -1 : 0;
  for (p = args; !nilp(p); p = cdr(p)) {
    switch (mode) {
    case BIT_AND: r &= car(p)->value.integer; break;
    case BIT_IOR: r |= car(p)->value.integer; break;
    default:      r ^= car(p)->value.integer; break;
    }
  }
  return make_integer_node(r);
}

node_t *builtin_bitwise_and(node_t *args) { return bitwise(args, BIT_AND); }
node_t *builtin_bitwise_ior(node_t *args) { return bitwise(args, BIT_IOR); }

node_t *builtin_bitwise_xor(node_t *args) { return bitwise(args, BIT_XOR); }

node_t *builtin_bitwise_not(node_t *args) {
  if (!check_args(args, "i"))
    return NULL;
  return make_integer_node(~car(args)->value.integer);
}

/* (arithmetic-shift n count): n * 2^count. A negative count shifts right,
   keeping the sign (so -1 >> anything is -1). A left shift that loses
   significant bits is a range error, like any other overflow. */
node_t *builtin_arithmetic_shift(node_t *args) {
  integer_t n, count, result;
  if (!check_args(args, "ii"))
    return NULL;
  n = car(args)->value.integer;
  count = cadr(args)->value.integer;
  if (count < 0) {
    result = count <= -15 ? (n < 0 ? -1 : 0) : n >> -count;
  } else if (n == 0) {
    result = 0;
  } else {
    if (count >= 15 ||
        (integer_t)((uint16_t)n << count) >> count != n) {  /* bits lost */
      _eval_error = et_range;
      return NULL;
    }
    result = (integer_t)((uint16_t)n << count);
  }
  return make_integer_node(result);
}

/*
 * Builtin registration table.
 *
 * Each entry costs ZERO node-heap blocks: the name/function pair is stored
 * in the interned symbol itself (sym_builtin), not as an environment
 * binding.  Adding a builtin = one line here + the function.  The table is
 * const, so it lives in program/ROM space, not the scarce $A000 heap.
 */
typedef struct {
  const char *name;
  function_t  fn;
} builtin_reg_t;

node_t *builtin_load(node_t *args);   /* load.c */

static const builtin_reg_t builtin_table[] = {
  { "+", builtin_add },
  { "-", builtin_sub },
  { "*", builtin_mul },
  { "/", builtin_div },
  { "remainder", builtin_remainder },
  { "modulo", builtin_modulo },
  { "quotient", builtin_quotient },
  { "<", builtin_lt },
  { "<=", builtin_le },
  { "=", builtin_eq },
  { "eq?", builtin_eqp },
  { "eqv?", builtin_eqp },
  { ">=", builtin_ge },
  { ">", builtin_gt },
  { "abs", builtin_abs },
  { "number?", builtin_numberp },
  { "integer?", builtin_integerp },
  { "exact?", builtin_exactp },
  { "inexact?", builtin_inexactp },
  { "exact", builtin_exact },
  { "floor", builtin_floor },
  { "fp-func", builtin_fp_func },
  { "apply", builtin_apply },
  { "arithmetic-shift", builtin_arithmetic_shift },
  { "banner", builtin_banner },
  { "bitwise-and", builtin_bitwise_and },
  { "bitwise-ior", builtin_bitwise_ior },
  { "bitwise-xor", builtin_bitwise_xor },
  { "bitwise-not", builtin_bitwise_not },
  { "car", builtin_car },
  { "cdr", builtin_cdr },
  { "char->integer", builtin_asc },
  { "cons", builtin_cons },
  { "write-char", builtin_chrout },
  { "display", builtin_display },
  { "newline", builtin_newline },
  { "void", builtin_void },
  { "load", builtin_load },
  { "version", builtin_version },
  { "explode", builtin_explode },
  { "symbol-length", builtin_symbol_length },
  { "symbol-append", builtin_symbol_append },
  { "subsymbol", builtin_subsymbol },
  { "gensym", builtin_gensym },
  { "implode", builtin_implode },
  { "implode-symbol", builtin_implode_symbol },
  { "exit", builtin_exit },
  { "free", builtin_free },
  { "integer->char", builtin_chr },
  { "read-char", builtin_read_char },
  { "read-line", builtin_read_line },
  { "read", builtin_read },
  { "current-jiffy", builtin_current_jiffy },
  { "jiffies-per-second", builtin_jiffies_per_second },
  { "length", builtin_length },
  { "list", builtin_list },
  { "reverse", builtin_reverse },
  { "append", builtin_append },
  { "null?", builtin_nilp },
  { "symbol?", builtin_symbolp },
  { "pair?", builtin_pairp },
  { "peek", builtin_peek },
  { "peekw", builtin_peekw },
  { "poke", builtin_poke },
  { "pokew", builtin_pokew },
  { "sys", builtin_sys },
  { "call", builtin_call },
  { 0, 0 }
};

void load_builtins(node_t *env) {
  const builtin_reg_t *b;

  /* Value constants still live as ordinary environment bindings
     (a handful of nodes; these are data, not functions). */
  make_binding(env, make_symbol_node("nil"), nil);
  true = make_symbol_node("#t"); gc_push_root(true);  /* root across the next allocation */
  make_binding(env, make_symbol_node("true"), true); gc_pop_root();
  /* #t is how true prints, so it must read back: bind it to itself (true
     is already reachable via the "true" binding, so no root needed). */
  make_binding(env, true, true);
  make_binding(env, make_symbol_node("#f"), nil);
  make_binding(env, make_symbol_node("false"), nil);

  /* Functions are registered on their symbols — zero heap nodes. */
  for (b = builtin_table; b->name; ++b)
    intern_builtin(b->name, b->fn);
}
