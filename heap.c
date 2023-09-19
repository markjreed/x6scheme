// heap allocator with mark/sweep garbage collecting
#include "heap.h"
#include "lists.h"
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#define HEAP_SIZE 1000

static block_t _heap[HEAP_SIZE];
static int next_block = HEAP_SIZE-1;
static block_t *free_list = (block_t *)0;
static block_t *heap_top = (block_t *)0;

int blocks_available() {
  int count = next_block + 1;
  block_t *p;
  for (p = free_list; p; p=p->next)
    count++;
  return count;
}

node_t *make_node(node_type_t type) {
    block_t *block;
    if (free_list) {
      block = free_list;
      free_list = free_list->next;
    } else if (next_block < 0) {
      return (node_t *)0;
    } else {
      block = &(_heap[next_block--]);
    }
    block->marked = 0;
    block->next = heap_top;
    block->data.type = type;
    heap_top = block;
    // printf("+%d\n", sizeof(block_t)); //putchar('+');
    return &(block->data);
}

void free_block(block_t *block) {
  if (block == &(_heap[next_block+1]))
    next_block++;
  else {
    block->next = free_list;
    free_list = block;
  }
}

void mark_reachable(node_t *head) {
  block_t *block;
  while (!nilp(head)) {
    block = (block_t*)((size_t)head - offsetof(block_t, data));
    assert(&(block->data) == head);
    if (block->marked) {
      return;
    }
    block->marked = 1;
    if (head->type == nt_function && !head->value.function.is_native)
      mark_reachable(head->value.function.body.closure);
    else if (head->type != nt_pair)
      break;
    mark_reachable(car(head));
    assert(cdr(head) != head);
    head = cdr(head);
  }
}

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
      // printf("-%d\n", sizeof(block_t));//putchar('-');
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

  for (block = heap_top; block; block= block->next)
    block->marked = 0;
}

void gc(node_t *env) {
  mark_reachable(env);
  sweep_unreachable();
  unmark_all();
}
