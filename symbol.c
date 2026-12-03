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
 * Symbol storage. Symbols (structs and names) are never freed, so they are
 * bump-allocated: no per-block overhead, no fragmentation.
 *
 * On the X16 the first 1 KB comes from "golden RAM", $0400-$07FF, which the
 * KERNAL leaves free for programs and the cc65 cx16 config doesn't use. This
 * keeps the builtin and prelude names out of the small cc65 C heap (between
 * the end of BSS and the C stack). Once the arena is full, allocation falls
 * back to malloc. Host builds use malloc only, so ASan still checks them.
 *
 * A NULL result must never be written through: on the X16, address $0000 is
 * the RAM-bank register, so the write would switch out the node heap at
 * $A000 and silently corrupt everything. Running out panics instead.
 */
#if defined(__CX16__)
#define SYM_ARENA_START ((char *)0x0400)
#define SYM_ARENA_END   ((char *)0x0800)
static char *sym_arena_next = SYM_ARENA_START;
#endif

static void *sym_alloc(size_t size) {
  void *p;
#if defined(__CX16__)
  if (size <= (size_t)(SYM_ARENA_END - sym_arena_next)) {
    p = sym_arena_next;
    sym_arena_next += size;
    return p;
  }
#endif
  p = malloc(size);
  if (!p)
    panic("out of symbol memory");
  return p;
}

/* Bytes left in the golden-RAM symbol arena (0 on host builds). */
unsigned int sym_arena_avail(void) {
#if defined(__CX16__)
  return (unsigned int)(SYM_ARENA_END - sym_arena_next);
#else
  return 0;
#endif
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
  p->node.type = nt_symbol;
  sym_needs_pipes(p) = needs_pipes;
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
  sym_needs_pipes(p) = 0; /* print as #:g1, not |#:g1| */
  sym_builtin(p) = (function_t)0;
  sym_bound(p) = 0;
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

