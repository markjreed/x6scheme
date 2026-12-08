#include "nonstdio.h"
#include "panic.h"
#include "types.h"
#include <stdlib.h>
#include <string.h>

#ifdef __CC65__
/* Compile-time check: symbol memory is the tight resource, so catch any
   growth of symbol_t (string + next + embedded 5-byte node). */
typedef char symbol_t_is_9_bytes[sizeof(symbol_t) == 9 ? 1 : -1];
#endif
/* maintain the list of interned symbols */
symbol_t *symbols = (symbol_t *)0;

/* extra characters considered alphabetic for symbol purposes */
char extended_alpha[] = "+-*/@#$%^&_=<>~.?![]{}";

char issymalpha(char ch) {
  char *p;
  char result = 0;

  if (ch >= 'a' && ch <= 'z')
    result = 1;
  else
    for (p=extended_alpha; *p; ++p) 
      if (*p == ch) {
        result = 1;
        break;
      }
  return result;
}

/* Compute whether a symbol name needs |pipe| quoting when printed. */
static char compute_needs_pipes(const char *string) {
  const char *s = string;
  char needs_pipes;
  if (s[0] == '.' && !s[1])
    return 1;          /* a bare "." would read back as the dotted-pair dot */
  if (!(needs_pipes = !issymalpha(*s++))) {
    while (*s) {
      if (!issymalpha(*s) && !(*s >= '0' && *s <= '9')) {
        needs_pipes = 1;
        break;
      }
      s++;
    }
  }
  return needs_pipes;
}

/* Find an existing interned symbol matching 'string', or NULL. An exact
   comparison is enough: the reader lowercases names outside |...|, and a
   name that doesn't need pipes contains no uppercase letters, so a
   case-insensitive match would find nothing more. (cc65's strcasecmp
   folds PETSCII case, not ASCII, so it was wrong in ISO mode anyway.) */
static symbol_t *find_symbol(const char *string, char needs_pipes) {
  symbol_t *p;
  for (p = symbols; p; p = p->next) {
    if (needs_pipes == sym_needs_pipes(p) && 0 == strcmp(p->string, string))
      return p;
  }
  return (symbol_t *)0;
}

/*
 * Main-RAM storage, without cc65's malloc/free (about 850 bytes of code).
 * Symbols (structs and names) are never freed, so they are bump-allocated
 * from up to three areas, in this order:
 *  1. golden RAM, $0400-$07FF, which the KERNAL leaves free for programs
 *     and the cc65 cx16 config doesn't use;
 *  2. the prelude's source text, which run_prelude hands over as it is
 *     consumed (mem_reclaim): the parser only moves forward and the
 *     reader copies names, so text before the parse position is dead;
 *  3. the gap between the end of the program's BSS and the bottom of the
 *     C stack. Symbols take it from the bottom; load's buffers are taken
 *     from the top (mem_take_top) and given back in reverse order, since
 *     loads nest.
 * Host builds use malloc for symbols, so ASan still checks them.
 *
 * A NULL result must never be written through: on the X16, address $0000 is
 * the RAM-bank register, so the write would switch out the node heap at
 * $A000 and silently corrupt everything. Running out panics instead.
 */
#if defined(__CX16__)
extern char _BSS_RUN__[], _BSS_SIZE__[], _HIMEM__[], _STACKSIZE__[];
static char *golden_next = (char *)0x0400;
#define GOLDEN_END ((char *)0x0800)
static char *text_next, *text_end;     /* reclaimed prelude text */
static char *gap_lo, *gap_hi;          /* the gap: symbols up, buffers down */
static void gap_init(void) {
  if (!gap_lo) {
    gap_lo = _BSS_RUN__ + (unsigned)_BSS_SIZE__;
    gap_hi = _HIMEM__ - (unsigned)_STACKSIZE__;
  }
}
/* The prelude text from 'from' up to 'upto' is no longer needed. Calls come
   in order, each continuing where the last one stopped. */
void mem_reclaim(char *from, char *upto) {
  if (!text_end)
    text_next = from;
  text_end = upto;
}
/* Take size bytes from the top of the gap (NULL if there isn't room);
   give them back with mem_give_top, most recent first. */
char *mem_take_top(unsigned size) {
  gap_init();
  if ((unsigned)(gap_hi - gap_lo) < size)
    return (char *)0;
  gap_hi -= size;
  return gap_hi;
}
void mem_give_top(unsigned size) { gap_hi += size; }
static void *sym_alloc(size_t size) {
  char *p;
  if (size <= (size_t)(GOLDEN_END - golden_next)) {
    p = golden_next;
    golden_next += size;
  } else if (size <= (size_t)(text_end - text_next)) {
    p = text_next;
    text_next += size;
  } else {
    gap_init();
    if (size > (size_t)(gap_hi - gap_lo))
      panic("out of symbol memory");
    p = gap_lo;
    gap_lo += size;
  }
  return p;
}
/* Bytes of main RAM left for symbols (and load's buffers). */
unsigned int mem_avail(void) {
  gap_init();
  return (unsigned)(GOLDEN_END - golden_next) + (unsigned)(text_end - text_next) +
         (unsigned)(gap_hi - gap_lo);
}
#else
static void *sym_alloc(size_t size) {
  void *p = malloc(size);
  if (!p)
    panic("out of symbol memory");
  return p;
}
unsigned int mem_avail(void) { return 0; }
#endif
static char *sym_strdup(const char *string) {
  char *p = (char *)sym_alloc(strlen(string) + 1);
  strcpy(p, string);
  return p;
}

/* Allocate and link a new symbol. If 'copy' is set, strdup the name;
   otherwise store the pointer directly (for static string literals). */
static symbol_t *new_symbol(const char *string, char needs_pipes, char copy) {
  symbol_t *p = (symbol_t *)sym_alloc(sizeof(symbol_t));
  p->string = copy ? sym_strdup(string) : (char *)string;
  p->node.type = nt_symbol;
  sym_flags(p) = needs_pipes;   /* SYM_PIPES or 0 */
  sym_builtin(p) = (function_t)0;
  sym_bound(p) = 0;
  p->next = symbols;
  symbols = p;
  return p;
}

symbol_t *intern(const char *string) {
  char needs_pipes = compute_needs_pipes(string);
  symbol_t *p = find_symbol(string, needs_pipes);
  if (p)
    return p;
  return new_symbol(string, needs_pipes, 1 /* copy */);
}

/*
 * Register a builtin: intern its (static, literal) name and attach the
 * function pointer.  Costs no node-heap blocks — the binding lives in the
 * symbol itself.  The name is NOT strdup'd, since builtin names are string
 * literals that live in program space for the life of the program.
 */
symbol_t *intern_builtin(const char *string, function_t fn) {
  char needs_pipes = compute_needs_pipes(string);
  symbol_t *p = find_symbol(string, needs_pipes);
  if (!p)
    p = new_symbol(string, needs_pipes, 0 /* don't copy literal */);
  sym_builtin(p) = fn;
  return p;
}

/*
 * (gensym): a fresh UNINTERNED symbol named #:gN. It is never linked into
 * the symbol table, so no symbol the reader produces can ever be the same
 * symbol, even one spelled "#:g1". Symbols are not garbage-collected, so
 * each call permanently costs one symbol_t plus its name (~14 bytes) of
 * symbol memory.
 */
symbol_t *gensym(void) {
  static unsigned int counter = 0;
  char name[10];          /* "#:g" + up to 5 digits + NUL */
  char digits[6];
  char n = 0, i = 3;
  unsigned int v = ++counter;
  symbol_t *p;
  do {
    digits[(int)n++] = (char)('0' + v % 10);
    v /= 10;
  } while (v);
  name[0] = '#'; name[1] = ':'; name[2] = 'g';
  while (n)
    name[(int)i++] = digits[(int)--n];
  name[(int)i] = '\0';
  p = (symbol_t *)sym_alloc(sizeof(symbol_t));
  p->string = sym_strdup(name);
  p->node.type = nt_symbol;
  sym_flags(p) = 0;       /* print as #:g1, not |#:g1| */
  sym_builtin(p) = (function_t)0;
  sym_bound(p) = 0;
  p->next = (symbol_t *)0;
  return p;
}

