# x6scheme Fix Tasks

## Bugs
- [x] 1. Fix `free()` on heap-pool nodes — removed bogus `free(result)` calls from `builtin_add/sub/mul/div/mod/bitwise_and/ior/xor`.
- [x] 2. Fix `define` to bind only in the current frame — `make_binding` now uses `find_local_binding`; only `set!` calls `set_binding` which walks parents.
- [x] 3. Fix `bitwise-not` mapped to wrong function — was pointing to `builtin_bitwise_xor`, now correctly points to `builtin_bitwise_not`.
- [x] 4. Remove duplicate `"call"` registration in `load_builtins`.

## Performance
- [x] 5. Replace `strcasecmp` special-form dispatch in `eval()` with pre-interned symbol pointer comparisons — `eval_init()` interns the 7 special-form names at startup; dispatch is now pointer equality.
- [x] 6. Eliminate `copy_list` in argument evaluation — args evaluated in-place; `copy_list` function removed.
- [x] 7. Replace `length(args) != 3` check in `if`-form with direct nil checks — 4 pointer dereferences instead of a list traversal.
- [x] 8. Add `-O` optimization flag to the Makefile.

## Memory
- [x] 9. Implement tail-call optimization (TCO) in `eval` via `goto` loop — `eval` is now an iterative loop; tail positions (`if` branches, last lambda body form, direct closure calls) use `goto top` instead of recursing. The C stack depth is now bounded by non-tail calls only (e.g. evaluating arguments and non-final body forms).

## Stretch
- [ ] 10. Hash the symbol intern table — replace the O(n) linked-list scan in `intern()` with a fixed-size open-addressing hash table.
