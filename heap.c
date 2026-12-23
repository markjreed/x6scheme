// heap allocator with mark/sweep garbage collecting
#include "heap.h"
#include "lists.h"
#include "page.h"
#include "panic.h"
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* static locals avoid cc65's slow software-stack addressing; valid only for
   non-recursive functions, so mark_reachable (recursive) is excluded. */
#pragma static-locals(on)
/* The 8KB window holds 8192/5 = 1638 five-byte blocks. */
#define HEAP_SIZE 1638
/* GC flags kept in the node's type byte (real types are 0..9). */
#define GC_MARK  0x40   /* reachable during the current collection */
#define nt_free  0x20   /* block is on the free list */

/*
 * The heap occupies the 8KB banked-RAM window at $A000 on the cx16 target.
 * For host-side testing (no fixed memory map), HEAP_BASE can be overridden
 * to point at a normal static buffer so the interpreter core can run and be
 * tested natively.
 */
#ifdef HEAP_HOSTED
static block_t _heap_storage[HEAP_SIZE];
#define _heap _heap_storage
#else
#define _heap ((block_t *)0xA000)
#endif
/* Blocks [fresh, heap_end) have been handed out at some point; blocks
   below fresh have never been allocated. Fresh blocks are taken downward. */
static block_t *heap_end = _heap + HEAP_SIZE;
static block_t *fresh = _heap + HEAP_SIZE;
static block_t *free_list = (block_t *)0;   /* linked through value.pair.car */

/*
 * Permanent blocks. gc_seal_request() (after the prelude and after each
 * load) makes the next gc() a full collection that then marks every block
 * still in use as permanent. A later collection doesn't trace into a
 * permanent block and doesn't free it, so its cost depends on the nodes
 * allocated since the seal, not on all the library code.
 *
 * The flag is a bitmap with one bit per block. The sweep walks blocks in
 * order, so it keeps a running bit position and skips 8 permanent blocks
 * at a time where a bitmap byte is $FF; marking and the write barrier
 * divide by 5, but they now see only the nodes allocated since the seal
 * and the permanent ones those point at.
 *
 * A permanent node can be written to: define or set! on a library binding,
 * a new global (the global env's cdr), a displacing macro expanding inside
 * library code. Each such store calls gc_wb(); the node is remembered and
 * its car and cdr are extra roots until the next seal. If more than
 * MAX_REMEMBERED nodes are written, the bitmap is cleared (everything is
 * collected again, as before) until the next seal.
 *
 * Permanent nodes that become garbage (a redefined library function, the
 * forms a macro expansion displaced) stay allocated until the next seal.
 */
#define PERM_BYTES ((HEAP_SIZE + 7) / 8)   /* the last byte is never $FF */
static unsigned char perm_bits[PERM_BYTES];
static const unsigned char bit_mask[8] = { 1, 2, 4, 8, 16, 32, 64, 128 };
/* Block number of a node; out of range (>= HEAP_SIZE) for a non-heap one. */
#define PERM_INDEX(p) (((unsigned int)(p) - (unsigned int)_heap) / sizeof(block_t))
static unsigned char is_perm(unsigned int i) {
  return perm_bits[i >> 3] & bit_mask[i & 7];
}
#define MAX_REMEMBERED 16
static node_t *remembered[MAX_REMEMBERED];
static unsigned char remembered_count = 0;
unsigned char gc_seal_wanted = 0;
static unsigned char sealing = 0;    /* this sweep makes survivors permanent */
#define FREE_NEXT(b) ((block_t *)((b)->value.pair.car))

/*
 * GC roots. The REPL registers the global environment as the base root.
 * eval() and eval_args() push the nodes they are mid-way through building
 * (which are not yet reachable from the global env) so an emergency GC
 * triggered from make_node() won't free them. This is what lets collection
 * happen DURING a single expression's evaluation, not just between REPL
 * lines.
 */
/* Each level of non-tail recursion uses about 4 roots and about 58 bytes of
   the 2K C stack, so the C stack runs out after roughly 35 levels (~140
   roots). eval() refuses to go deeper well before either limit (see
   EVAL_ROOT_HEADROOM in heap.h). Must stay below 256: the count is a byte. */
node_t *gc_roots[MAX_GC_ROOTS];   /* not static: rootglue.s uses them */
unsigned char gc_root_count = 0;
static node_t *gc_base_root = (node_t *)0;   /* the global environment */

void gc_set_base(node_t *env) { gc_base_root = env; }
node_t *gc_get_base(void) { return gc_base_root; }

/* A single always-marked "current evaluation environment" slot, kept
   current by eval(). The active frame chain is never reachable from the
   global env, so it needs its own protected slot during evaluation. */
node_t *gc_cur_env = (node_t *)0;
node_t *gc_get_cur_env(void) { return gc_cur_env; }
/* On the X16 these five are in rootglue.s (keep the two in step). */
#ifndef __CX16__
node_t *gc_set_cur_env(node_t *env) {
  node_t *prev = gc_cur_env;
  gc_cur_env = env;
  return prev;   /* return the previous value so callers can restore it */
}

void gc_push_root(node_t *n) {
  /* An unprotected root means a live node can be swept by the next
     emergency GC and silently reused (this is what broke (fib 12) when the
     limit was 32). eval() reports "Recursion too deep" before this can
     happen, so reaching it is an interpreter bug. */
  if (gc_root_count >= MAX_GC_ROOTS)
    panic("gc root stack overflow");
  gc_roots[gc_root_count++] = n;
}

void gc_pop_root(void) {
  if (gc_root_count)
    gc_root_count--;
}

unsigned char gc_root_mark(void) { return gc_root_count; }
void gc_root_reset(unsigned char mark) { gc_root_count = mark; }
#endif
void gc_set_root(unsigned char i, node_t *n) {
  if (i < gc_root_count && i < MAX_GC_ROOTS)
    gc_roots[i] = n;
}
int blocks_available() {
  int count = (int)(fresh - _heap);
  block_t *p;
  for (p = free_list; p; p = FREE_NEXT(p))
    count++;
  return count;
}

/* Mark+sweep from the base root plus all pushed roots. Declared here;
   defined after the mark/sweep helpers below. */
static void gc_collect_roots(void);

static block_t *take_block(void) {
  block_t *block;
  if (free_list) {
    block = free_list;
    free_list = FREE_NEXT(block);
    return block;
  }
  if (fresh != _heap)
    return --fresh;
  return (block_t *)0;
}

/* Nonzero while page_in rebuilds a body: no collection may run, because
   the half-built structure isn't rooted. gc_reserve makes sure it won't
   need one. */
unsigned char gc_inhibit = 0;
void gc_reserve(unsigned n) {
  if ((unsigned)blocks_available() < n) {
    gc_collect_roots();
    if ((unsigned)blocks_available() < n)
      panic("out of memory");
  }
}
node_t *make_node(node_type_t type) {
  block_t *block;
#ifdef HEAP_HOSTED
  /* Symbol nodes live inside their symbol_t (see types.h); a heap one
     would make sym_of() point at garbage. */
  if (type == nt_symbol)
    panic("make_node(nt_symbol): use symbol_node()");
#endif
#ifdef GC_STRESS
  /* Test builds only: collect before EVERY allocation, so any live node
     that isn't rooted gets freed (and is caught by ASan / bad types) right
     away instead of only when the heap happens to run out. */
  if (!gc_inhibit)
    gc_collect_roots();
#endif
  block = take_block();
  if (!block && gc_inhibit)
    panic("out of memory");      /* page_in reserved what it needs: a bug */
  if (!block) {
    /* Heap exhausted. Try an emergency collection using the registered
       roots (global env + in-flight nodes), then retry once. Only panic
       if that still leaves nothing. */
    gc_collect_roots();
    block = take_block();
    if (!block) {
      panic("out of memory");
      return (node_t *)0;   /* unreachable; panic does not return */
    }
  }
  block->type = type;
  return block;
}

void free_block(block_t *block) {
  block->type = nt_free;
  if (block == fresh) {
    fresh++;              /* lowest allocated block: just return it */
  } else {
    block->value.pair.car = (node_t *)free_list;
    free_list = block;
  }
}

/*
 * Marking recurses into cars (cdrs are a loop), so deeply nested data, e.g.
 * 200 levels of (list (list ...)), would overflow the 6502's 256-byte
 * hardware stack: a collection can start when eval is already deep. So it
 * recurses only MARK_MAX_DEPTH levels, and only while the hardware stack
 * has MARK_HW_MIN bytes left; past that it leaves the car unmarked and sets
 * mark_overflow. finish_marking then rescans the heap for marked nodes with
 * unmarked cars and marks from those, until nothing more was skipped.
 */
#define MARK_MAX_DEPTH 24
#define MARK_HW_MIN 0x28
static unsigned char mark_depth;
static char mark_overflow;
#ifdef __CC65__
static unsigned char mark_sp;   /* scratch for tsx */
#endif
#pragma static-locals(off)
void mark_reachable(node_t *head) {
  node_type_t t;
  while (!nilp(head)) {
    /* Only heap nodes are marked. Others (nil, the unspecified value, the
       node embedded in each symbol) are static: marking would set a bit in
       their type byte that no sweep ever clears. Symbol nodes are the
       common case, so this one range test also keeps them cheap. */
    if ((uintptr_t)head < (uintptr_t)fresh ||
        (uintptr_t)head >= (uintptr_t)heap_end)
      return;
    t = head->type;
    if (t & GC_MARK)
      return;
    if (is_perm(PERM_INDEX(head)))
      return;
    head->type = t | GC_MARK;
    if (t == nt_float) {           /* mark its extension node, a leaf */
      head = head->value.fl.ext;
      continue;
    }
    if (t != nt_closure && t != nt_pair && t != nt_macro)
      break;
#ifdef __CC65__
    __asm__("tsx");
    __asm__("stx %v", mark_sp);
    if (mark_depth >= MARK_MAX_DEPTH || mark_sp < MARK_HW_MIN)
#else
    if (mark_depth >= MARK_MAX_DEPTH)
#endif
    {
      mark_overflow = 1;           /* the car is marked by finish_marking */
    } else {
      ++mark_depth;
      mark_reachable(car(head));
      --mark_depth;
    }
    /* No cycle check needed: head is already marked, so a cdr that loops
       back stops at the GC_MARK test above. (An assert here used to pull
       cc65's whole printf family into the build via its failure handler.) */
    head = cdr(head);
  }
}
#pragma static-locals(on)

/* Mark what mark_reachable skipped: the unmarked cars of marked nodes. */
static void finish_marking(void) {
  block_t *b;
  node_t *c;
  while (mark_overflow) {
    mark_overflow = 0;
    for (b = fresh; b != heap_end; b++) {
      if (!(b->type & GC_MARK))
        continue;
      switch (b->type & ~GC_MARK) {
      case nt_pair: case nt_closure: case nt_macro:
        c = b->value.pair.car;
        if ((uintptr_t)c >= (uintptr_t)fresh && (uintptr_t)c < (uintptr_t)heap_end &&
            !(c->type & GC_MARK))
          mark_reachable(c);
      }
    }
  }
}
/* Free every unmarked allocated block and clear the mark on the rest; when
   sealing, make the rest permanent. Permanent blocks are never marked
   (mark_reachable stops at them), so they need no work here. */
void sweep_unreachable() {
  block_t *b = fresh;
  unsigned int i = (unsigned int)(fresh - _heap);
  unsigned char *pb = perm_bits + (i >> 3);
  unsigned char bit = bit_mask[i & 7];
  node_type_t t;
  while (b != heap_end) {
    if (bit == 1 && *pb == 0xFF) {
      b += 8;                    /* 8 permanent blocks */
      ++pb;
      continue;
    }
    t = b->type;
    if (t & GC_MARK) {
      b->type = t & ~GC_MARK;
      if (sealing)
        *pb |= bit;
    } else if (t != nt_free && !(*pb & bit)) {
      free_block(b);
    }
    ++b;
    bit <<= 1;
    if (!bit) {
      bit = 1;
      ++pb;
    }
  }
}

static void unseal(void) {
  memset(perm_bits, 0, sizeof(perm_bits));
  remembered_count = 0;
}

/* The permanent nodes written to since the seal can point at newer nodes;
   their car and cdr are roots. */
static void mark_remembered(void) {
  unsigned char i;
  for (i = 0; i < remembered_count; i++) {
    mark_reachable(car(remembered[i]));
    mark_reachable(cdr(remembered[i]));
  }
}

/* Write barrier: call after storing into the car or cdr of node n. */
void gc_wb(node_t *n) {
  unsigned char i;
  unsigned int k = PERM_INDEX(n);
  if (k >= HEAP_SIZE || !is_perm(k))
    return;
  for (i = 0; i < remembered_count; i++)
    if (remembered[i] == n)
      return;
  if (remembered_count == MAX_REMEMBERED)
    unseal();                    /* until the next gc_seal_request */
  else
    remembered[remembered_count++] = n;
}

/* Collection between top-level forms. After gc_seal_request() it is a full
   collection, and whatever survives becomes permanent. */
void gc(node_t *env) {
  char seal = gc_seal_wanted;
  if (seal) {
    gc_seal_wanted = 0;
    unseal();
    page_collect(2);             /* nothing is running: drop every body, */
    page_out_all(env);           /* and page out the new code */
  }
  sealing = seal;                /* (page_out_all may collect: not sealing then) */
  mark_reachable(env);
  mark_remembered();
  page_collect(1);               /* drop resident bodies not used lately, mark the rest */
  finish_marking();
  sweep_unreachable();
  sealing = 0;
}

/* Emergency / mid-expression collection: mark from the base root (global
   env) and every pushed root, then sweep. Used by make_node when the heap
   is exhausted. Safe to call any time the pushed roots accurately cover the
   live-but-not-yet-env-reachable nodes. */
static void gc_collect_roots(void) {
  unsigned char i;
  if (gc_base_root)
    mark_reachable(gc_base_root);
  if (gc_cur_env)
    mark_reachable(gc_cur_env);
  for (i = 0; i < gc_root_count && i < MAX_GC_ROOTS; i++)
    if (gc_roots[i])
      mark_reachable(gc_roots[i]);
  mark_remembered();
  page_collect(0);               /* resident bodies stay while code may be running */
  finish_marking();
  sweep_unreachable();
}
