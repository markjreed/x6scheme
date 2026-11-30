// heap allocator with mark/sweep garbage collecting
#include "heap.h"
#include "lists.h"
#include "panic.h"
#include <assert.h>
#include <stddef.h>
#include <stdlib.h>

/* static locals avoid cc65's slow software-stack addressing; valid only for
   non-recursive functions, so mark_reachable (recursive) is excluded. */
#pragma static-locals(on)
#define HEAP_SIZE 1024

/*
 * The heap occupies the 8KB banked-RAM window at $A000 on the cx16 target.
 * For host-side testing (no fixed memory map), HEAP_BASE can be overridden
 * to point at a normal static buffer so the interpreter core can run and be
 * tested natively.
 */
#ifdef HEAP_HOSTED
static block_t _heap_storage[HEAP_SIZE];
static block_t *_heap = _heap_storage;
#else
static block_t *_heap = (block_t *)0xA000;
#endif
static int next_block = HEAP_SIZE - 1;
static block_t *free_list = (block_t *)0;
static block_t *heap_top = (block_t *)0;

/*
 * GC roots. The REPL registers the global environment as the base root.
 * eval() and eval_args() push the nodes they are mid-way through building
 * (which are not yet reachable from the global env) so an emergency GC
 * triggered from make_node() won't free them. This is what lets collection
 * happen DURING a single expression's evaluation, not just between REPL
 * lines.
 */
#define MAX_GC_ROOTS 32
static node_t *gc_roots[MAX_GC_ROOTS];
static unsigned char gc_root_count = 0;
static node_t *gc_base_root = (node_t *)0;   /* the global environment */

void gc_set_base(node_t *env) { gc_base_root = env; }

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
  if (gc_root_count < MAX_GC_ROOTS)
    gc_roots[gc_root_count] = n;
  /* If we overflow the root stack we still bump the count so the matching
     pop stays balanced; the (rare) overflowed root simply isn't protected.
     MAX_GC_ROOTS is sized above the interpreter's real nesting needs. */
  gc_root_count++;
}

void gc_pop_root(void) {
  if (gc_root_count)
    gc_root_count--;
}

int blocks_available() {
  int count = next_block + 1;
  block_t *p;
  for (p = free_list; p; p = p->next)
    count++;
  return count;
}

/* Mark+sweep from the base root plus all pushed roots. Declared here;
   defined after the mark/sweep helpers below. */
static void gc_collect_roots(void);

node_t *make_node(node_type_t type) {
  block_t *block;
  if (free_list) {
    block = free_list;
    free_list = free_list->next;
  } else if (next_block < 0) {
    /* Heap exhausted. Try an emergency collection using the registered
       roots (global env + in-flight nodes), then retry once. Only panic
       if that still leaves nothing. */
    gc_collect_roots();
    if (free_list) {
      block = free_list;
      free_list = free_list->next;
    } else if (next_block < 0) {
      panic("out of memory");
      return (node_t *)0;   /* unreachable; panic does not return */
    } else {
      block = &(_heap[next_block--]);
    }
  } else {
    block = &(_heap[next_block--]);
  }
  block->marked = 0;
  block->next = heap_top;
  block->data.type = type;
  heap_top = block;
  return &(block->data);
}

void free_block(block_t *block) {
  if (block == &(_heap[next_block + 1]))
    next_block++;
  else {
    block->next = free_list;
    free_list = block;
  }
}

#pragma static-locals(off)
void mark_reachable(node_t *head) {
  block_t *block;
  while (!nilp(head)) {
    block = (block_t *)((size_t)head - offsetof(block_t, data));
    assert(&(block->data) == head);
    if (block->marked) {
      return;
    }
    block->marked = 1;
    if (head->type != nt_closure && head->type != nt_pair)
      break;
    mark_reachable(car(head));
    assert(cdr(head) != head);
    head = cdr(head);
  }
}

#pragma static-locals(on)
void sweep_unreachable() {
  block_t *prev = (block_t *)0;
  block_t *block = heap_top;
  block_t *next;

  while (block) {
    while (block && !block->marked) {
      next = block->next;
      if (prev) {
        prev->next = next;
      } else {
        heap_top = next;
      }
      free_block(block);
      block = next;
    }
    prev = block;
    if (block)
      block = block->next;
  }
}

void unmark_all() {
  block_t *block;

  for (block = heap_top; block; block = block->next)
    block->marked = 0;
}

void gc(node_t *env) {
  mark_reachable(env);
  sweep_unreachable();
  unmark_all();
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
  unmark_all();
}
