#include "nonstdio.h"
#include "panic.h"
#include "types.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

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
  if (!(needs_pipes = !issymalpha(*s++))) {
    while (*s) {
      if (!issymalpha(*s) && !isdigit(*s)) {
        needs_pipes = 1;
        break;
      }
      s++;
    }
  }
  return needs_pipes;
}

/* Find an existing interned symbol matching 'string', or NULL. */
static symbol_t *find_symbol(const char *string, char needs_pipes) {
  symbol_t *p;
  for (p = symbols; p; p = p->next) {
    if (needs_pipes == p->needs_pipes) {
      if (0 == strcmp(p->string, string) ||
          (!needs_pipes && 0 == strcasecmp(p->string, string)))
        return p;
    }
  }
  return (symbol_t *)0;
}

/*
 * Checked allocation for symbol storage. Symbols live in the small cc65 C
 * heap (between the end of BSS and the C stack, under 2 KB on the cx16) and
 * are never freed, so it CAN run out. A NULL result must never be written
 * through: on the X16, address $0000 is the RAM-bank register, so the write
 * would switch out the node heap at $A000 and silently corrupt everything.
 */
static void *sym_alloc(size_t size) {
  void *p = malloc(size);
  if (!p)
    panic("out of symbol memory");
  return p;
}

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
  p->needs_pipes = needs_pipes;
  p->builtin = (function_t)0;
  p->bound = 0;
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
  p->builtin = fn;
  return p;
}

/*
 * (gensym): a fresh UNINTERNED symbol named #:gN. It is never linked into
 * the symbol table, so no symbol the reader produces can ever be the same
 * symbol, even one spelled "#:g1". Symbols are not garbage-collected, so
 * each call permanently costs one symbol_t plus its name (~13 bytes) of C
 * heap.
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
  p->needs_pipes = 0;     /* print as #:g1, not |#:g1| */
  p->builtin = (function_t)0;
  p->bound = 0;
  p->next = (symbol_t *)0;
  return p;
}

int total_symbol_size() {
  symbol_t *s;
  int total = 0;
  for (s=symbols; s; s=s->next) {
    total += strlen(s->string) + 1;
  }
  return total;
}

