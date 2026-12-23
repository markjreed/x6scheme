#ifndef __PAGE_H__
#define __PAGE_H__ 1
#include "types.h"
/*
 * Code paging. After the prelude and after each load, the bodies of the
 * global closures and macros are written to compact images in high RAM
 * banks and replaced in the node heap by one nt_paged stub each. The first
 * call rebuilds the body in the heap (page_in); between top-level
 * evaluations, bodies not used since the last collection are dropped again
 * (page_collect). A library then costs about 5 heap blocks per function
 * while idle instead of 9 to 60.
 */
void page_init(void);                /* find the image banks (X16); once, at startup */
void page_enable(char on);           /* tests: turn paging off or on */
char page_banks(void);               /* the RAM banks are there (after page_init) */
void page_out_all(node_t *env);      /* page out the global closures and macros */
node_t *page_in(node_t *pg);         /* the resident body of an nt_paged stub */
/* page_in sets this when it couldn't register the body in the resident
   table: the caller must then keep the body rooted while it runs. */
extern char page_caller_roots;
void page_collect(char evict);       /* GC hook: mark resident bodies; evict 1
                                        first drops the ones not used lately, 2 all */
unsigned page_resident_count(void);  /* for tests and measurement */
extern unsigned page_ins, page_outs; /* counters, for tests and measurement */
#endif
