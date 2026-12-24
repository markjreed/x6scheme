#ifndef __PRELUDE_H__
#define __PRELUDE_H__ 1
#include "types.h"

/* The baked-in library source, generated from prelude.scm (see prelude.c). */
extern const char prelude[];

/* Parse and evaluate the entire prelude into 'env'. Returns et_ok on
   success, or the first error encountered (prelude failures are build-time
   bugs, so the caller should treat a non-ok result as fatal). */
error_t run_prelude(node_t *env);

#endif
