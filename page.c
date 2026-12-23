/*
 * Code paging: closure and macro bodies in RAM banks. See page.h.
 *
 * A body is a list of forms. Its image is a count of the heap nodes needed
 * to rebuild it (2 bytes), then a little stack program, postfix:
 *   00              push nil
 *   80 lo hi        push a symbol (its node's address: never freed)
 *   81 lo hi        push an integer
 *   01-3F (n)       n times: pop d, pop a, push (a . d)
 *   FF              end: the value on top is the body
 * So (f x 2) is 80 f 80 x 81 02 00 00 03 FF. Anything else (a float, a
 * closure or builtin spliced into code by a macro, ...), more than
 * PAGE_STACK values pending, or an image that doesn't fit is not paged:
 * that function just stays in the heap. The reader is one loop; the
 * writer recurses only into the elements of a list.
 *
 * A stub is an nt_paged node: car is the rebuilt body or nil, cdr is a raw
 * 16-bit word, the image address in bits 0-14 and "used since the last
 * collection" in bit 15.
 *
 * Rebuilding a body (page_in) reserves the heap blocks it needs first and
 * then allocates with collection inhibited, so the half-built structure
 * needs no GC roots. Resident bodies are listed in a small table; the GC
 * marks them from there (the stubs are permanent and so aren't traced) and,
 * between top-level evaluations only, drops those not used since the
 * previous collection. During an evaluation nothing is dropped, so a
 * running function's code can't vanish. If the table is full, the body is
 * not registered and the caller roots it for as long as it runs.
 */
#include "page.h"
#include "heap.h"
#include "lists.h"
#include "panic.h"
#include <stdint.h>
#ifdef __CX16__
/* pageglue.s */
unsigned char img_init(void);
void __fastcall__ img_seek(unsigned addr);
unsigned char img_get(void);
void __fastcall__ img_put(unsigned char b);
#else
#include <string.h>
static unsigned char img_mem[32768];
static unsigned img_pos;
static void img_seek(unsigned addr) { img_pos = addr; }
static unsigned char img_get(void) { return img_mem[img_pos++]; }
static void img_put(unsigned char b) { img_mem[img_pos++] = b; }
/* Host pointers don't fit in 16 bits: images there hold an index into this
   table of the symbols seen so far. */
#define HOST_SYMS 4096
static node_t *host_syms[HOST_SYMS];
static unsigned host_nsyms;
static unsigned sym_code(node_t *x) {
  unsigned i;
  for (i = 0; i < host_nsyms; ++i)
    if (host_syms[i] == x)
      return i;
  if (host_nsyms == HOST_SYMS)
    panic("page.c: host symbol table full");
  host_syms[host_nsyms] = x;
  return host_nsyms++;
}
#define sym_node_of(v) (host_syms[v])
#endif
#ifdef __CX16__
#define sym_code(x) ((unsigned)(x))
#define sym_node_of(v) ((node_t *)(v))
#endif
#define IMAGE_BYTES 32768u
#define PAGE_TABLE 32          /* bodies resident at once, before the caller must root */
#define PAGE_MIN_NODES 6       /* smaller bodies aren't worth a stub */
#define PAGE_MAX_DEPTH 8       /* the C stack is small */
#define USED 0x8000u
#define PG_WORD(pg) (*(uint16_t *)&(pg)->value.pair.cdr)
unsigned page_ins, page_outs;
char page_caller_roots;
static char page_ok =
#ifdef __CX16__
  0;                           /* until page_init finds the banks */
#else
  1;
#endif
static unsigned image_top;
static char banks_ok;   /* the RAM banks exist (X16: set by page_init) */
static node_t *resident[PAGE_TABLE];
static unsigned char resident_n;
void page_enable(char on) { page_ok = on; }
char page_banks(void) {
#ifdef __CX16__
  return banks_ok;
#else
  return 1;
#endif
}
void page_init(void) {
#ifdef __CX16__
  banks_ok = page_ok = img_init();   /* the top banks, if there are 16 */
#endif
}
/* ---- writing an image ---- */
#define PAGE_STACK 48          /* values the reader may have pending */
static unsigned wpos;          /* next address; may pass IMAGE_BYTES */
static char bad;
static unsigned count;         /* heap nodes the body needs when rebuilt */
static unsigned char pending;  /* the reader's stack depth at this point */
static node_t *vs[PAGE_STACK]; /* the reader's value stack */
static void put(unsigned char b) {
  if (wpos >= IMAGE_BYTES)
    bad = 1;
  else
    img_put(b);
  ++wpos;
}
static void push3(unsigned char t, unsigned v) {
  put(t);
  put((unsigned char)v);
  put((unsigned char)(v >> 8));
  if (++pending > PAGE_STACK)
    bad = 1;
}
/* Write the program that pushes x. A list's elements are pushed in order,
   then its tail (nil or a dotted one), then one cons opcode per element. */
static void put_item(node_t *x) {
  unsigned char n = 0;
  while (x->type == nt_pair && !bad) {
    put_item(car(x));
    x = cdr(x);
    ++n;
  }
  if (nilp(x)) {
    put(0);
    if (++pending > PAGE_STACK)
      bad = 1;
  } else if (x->type == nt_symbol) {
    push3(0x80, sym_code(x));
  } else if (x->type == nt_integer) {
    push3(0x81, (unsigned)x->value.integer);
    ++count;
  } else {
    bad = 1;
  }
  if (n > 63)
    bad = 1;
  if (n) {
    put(n);
    pending -= n;
    count += n;
  }
}
/* Write body's image; return its address (with bit 15 clear), or 0xFFFF
   if it can't or shouldn't be paged. */
static unsigned serialize(node_t *body) {
  unsigned start = image_top;
  bad = 0;
  count = 0;
  pending = 0;
  wpos = start + 2;
  img_seek(wpos);
  put_item(body);
  put(0xFF);
  if (bad || count < PAGE_MIN_NODES)
    return 0xFFFF;
  img_seek(start);
  img_put((unsigned char)count);
  img_put((unsigned char)(count >> 8));
  image_top = wpos;
  return start;
}
/* ---- rebuilding ---- */
#pragma static-locals(push, on)
static node_t *rd(void) {
  static unsigned char sp, t;
  static unsigned v;
  static node_t *d;
  sp = 0;
  for (;;) {
    t = img_get();
    if (t == 0xFF)
      return vs[0];
    if (t && t < 0x80) {             /* t conses */
      do {
        d = vs[--sp];
        vs[sp - 1] = cons(vs[sp - 1], d);
      } while (--t);
      continue;
    }
    if (!t) {
      vs[sp++] = nil;
      continue;
    }
    v = img_get();
    v |= (unsigned)img_get() << 8;
    vs[sp++] = t == 0x80 ? sym_node_of(v) : make_integer_node((integer_t)v);
  }
}
#pragma static-locals(pop)
node_t *page_in(node_t *pg) {
  unsigned w = PG_WORD(pg), need;
  node_t *body = pg->value.pair.car;
  page_caller_roots = 0;
  if (!nilp(body)) {                       /* already resident */
    PG_WORD(pg) = w | USED;
    return body;
  }
  img_seek(w & ~USED);
  need = img_get();
  need |= (unsigned)img_get() << 8;
  gc_reserve(need);
  ++gc_inhibit;
  body = rd();
  --gc_inhibit;
  ++page_ins;
  PG_WORD(pg) = w | USED;
  if (resident_n < PAGE_TABLE) {
    pg->value.pair.car = body;
    resident[resident_n++] = pg;
  } else {
    page_caller_roots = 1;                 /* not registered: the caller roots it */
  }
  return body;
}
/* ---- the GC's part ---- */
/* evict: 0 = mark every resident body; 1 = first drop those not used
   since the last collection; 2 = drop them all */
void page_collect(char evict) {
  unsigned char i, j = 0;
  node_t *pg;
  for (i = 0; i < resident_n; ++i) {
    pg = resident[i];
    if (evict) {
      if (evict == 1 && (PG_WORD(pg) & USED)) {
        PG_WORD(pg) &= ~USED;              /* kept; used again, or gone next time */
      } else {
        pg->value.pair.car = nil;
        continue;
      }
    }
    mark_reachable(pg->value.pair.car);
    resident[j++] = pg;
  }
  resident_n = j;
}
unsigned page_resident_count(void) { return resident_n; }
/* ---- paging out ---- */
void page_out_all(node_t *env) {
  node_t *b, *v, *rest, *pg;
  unsigned addr;
  if (!page_ok)
    return;
  for (b = cdr(env); !nilp(b); b = cdr(b)) {
    v = cdr(car(b));
    if (v->type != nt_closure && v->type != nt_macro)
      continue;
    rest = cdr(v);                         /* (formals . body) */
    if (cdr(rest)->type != nt_pair)
      continue;                            /* already paged, or no body */
    addr = serialize(cdr(rest));
    if (addr == 0xFFFF)
      continue;
    pg = make_node(nt_paged);
    pg->value.pair.car = nil;
    PG_WORD(pg) = addr;
    cdr(rest) = pg;
    ++page_outs;
  }
}
