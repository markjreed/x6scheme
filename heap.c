// heap allocator with mark/sweep garbage collecting
#include "heap.h"
#include "lists.h"
#include "panic.h"
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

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
static node_t *gc_roots[MAX_GC_ROOTS];
static unsigned char gc_root_count = 0;
static node_t *gc_base_root = (node_t *)0;   /* the global environment */

void gc_set_base(node_t *env) { gc_base_root = env; }
node_t *gc_get_base(void) { return gc_base_root; }

/* A single always-marked "current evaluation environment" slot, kept
   current by eval(). The active frame chain is never reachable from the
   global env, so it needs its own protected slot during evaluation. */
static node_t *gc_cur_env = (node_t *)0;
node_t *gc_get_cur_env(void) { return gc_cur_env; }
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
  gc_collect_roots();
#endif
  block = take_block();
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
    head->type = t | GC_MARK;
    if (t == nt_float) {           /* mark its extension node, a leaf */
      head = head->value.fl.ext;
      continue;
    }
    if (t != nt_closure && t != nt_pair && t != nt_macro)
      break;
    mark_reachable(car(head));
    /* No cycle check needed: head is already marked, so a cdr that loops
       back stops at the GC_MARK test above. (An assert here used to pull
       cc65's whole printf family into the build via its failure handler.) */
    head = cdr(head);
  }
}
#pragma static-locals(on)

/* Free every unmarked allocated block and clear the mark on the rest. */
void sweep_unreachable() {
  block_t *b;
  node_type_t t;
  for (b = fresh; b != heap_end; b++) {
    t = b->type;
    if (t == nt_free)
      continue;
    if (t & GC_MARK)
      b->type = t & ~GC_MARK;
    else
      free_block(b);
  }
}

void gc(node_t *env) {
  mark_reachable(env);
  sweep_unreachable();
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
  sweep_unreachable();
}
