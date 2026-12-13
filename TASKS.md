# x6scheme Fix Tasks

## Current state and next steps (read this first)

State as of v0.19.6, on `main` (`short-integers` merged after v0.9.0):
- v0.6.0 added `(eq? a b)`, also registered as `eqv?` (`builtin_eqp`).
- v0.7.0 has one node per symbol; v0.7.1 `(poweroff)`; v0.8.0 the test
  and measurement make targets; v0.8.1 the REPL and arity fixes and
  `(cls)`; v0.8.2 memory work from item 4; v0.9.0 `and`/`or`/`cond` as
  special forms; v0.9.1 `quotient`/`remainder`/`modulo`; v0.10.0
  displacing macros; v0.11.0 `let`; v0.11.1 `nth`, `textio.l` fixes and
  fewer builtins; v0.11.2 `list-ref`; v0.11.3 the 256-byte REPL buffer
  and the special-form tag; v0.12.0 the `define` function shorthand;
  v0.13.0 `def` and `&` removed; v0.13.1 `current-jiffy`; v0.13.2
  `time.l`; v0.13.4 partial inlining in `eval.c`; v0.14.0 `graphics.l`;
  v0.15.0 named `let` and `do`; v0.15.2, v0.16.0 and v0.17.0 floats
  phases 1 (ROM math glue), 2 (literals, printing) and 3 (arithmetic,
  overflow to float, whole floats as integers) (item 3; entries under
  "Later additions"); v0.17.1 prelude trims and shared small integers;
  v0.18.0 no malloc/free, and `vpeek`/`vpoke`/`lsb`/`msb` in
  `graphics.l`; v0.19.0 `let*`; v0.19.1 `fizzbuzz.l` tables (integer
  division, start on the current row); v0.19.2 `symbol-length`,
  `symbol-append`, `subsymbol` and the long-symbol reader fix; v0.19.3
  this header; v0.19.4 a `fizzbuzz.l` sync; v0.19.5 `(time thunk)` in
  `time.l` and the `fizzbuzz-col` fix; v0.19.6 `split` in `strings.l`.
  `version.txt` and `.version` say 0.19.6. `textio.l`
  (screen/text routines) was added by hand after v0.9.1.

Under discussion, not started (item 1, one node per symbol, is done in
v0.7.0; item 5 in v0.8.1; parts of item 4 in v0.8.2):
2. `equal?` (recursive structural compare). Needed once there are
   `member`/`assoc`-style list functions. `eq?` and `eqv?` can stay the
   same function until floats exist; then `eqv?` must also require the same
   type (`(eqv? 2 2.0)` is false) while `=` compares numerically.
3. Floats (agreed plan; deferred until after more RAM savings, item 4):
   - New type, e.g. `nt_float`. Integers stay 16-bit; overflow promotes to
     float instead of the current range error (the `int_add`/`int_sub`/
     `int_mul`/`int_div` helpers in `builtins.c` are where to do it).
   - Use the X16 ROM math library (ROM bank 4; jump table at `$FE00+`; set
     `$01` = 4 around calls and restore). It works on 5-byte packed
     Microsoft-format floats (40 bits: 8-bit exponent, 32-bit mantissa
     with the sign in its top bit, ~9 digits).
   - Decided (after v0.13.3): full 5-byte precision, stored as TWO 5-byte
     nodes, so every other node stays 5 bytes and the heap stays at 1,638
     blocks. The float node (`nt_float`) holds a pointer to an extension
     node plus 2 of the float's bytes; the extension node (its own type,
     e.g. `nt_floatext`) holds the other 3 (one byte spare). The GC marks
     the extension from the float node; the allocator is unchanged.
     A float costs 10 bytes of heap and each float result allocates two
     nodes (root the first across the second allocation). Estimated extra
     code for the representation: ~100-150 bytes.
   - Rejected alternatives: (a) 4-byte floats in one node (drop the low
     mantissa byte): no representation cost, but a 24-bit mantissa holds
     integers exactly only up to 16,777,216, so a current Unix-style
     timestamp (~1.76e9) resolves to 128 seconds and `current-second`
     would be up to a minute off. (b) 6-byte nodes for everything: simplest,
     but the heap drops to 1,365 blocks (-17% for every pair, closure and
     frame) and each symbol's embedded node grows `symbol_t` to 10 bytes
     (~330 bytes more main RAM). (c) A float pool in another RAM bank: no
     node heap, but its own mark/sweep and bank switching on every access
     (~300-400 bytes of code, most complex).
   - Cost of float support itself, whatever the representation (estimates,
     main RAM): ROM-library glue 300-500 bytes, reader 200-300, printer
     ~100, arithmetic/comparison promotion and mixed arguments 400-600,
     builtins (`exact`/`inexact`, `floor`/`round`/`truncate`, `integer?`,
     `exact?`, ...) 200-400: about 1.2-2 KB, which would cut new-symbol
     capacity from ~280 to roughly 150-200. Hence the RAM work first.
   - Phase 1 done (ROM glue prototype; checked against the x16-rom and
     x16-docs sources): `fpglue.s` has one routine, `fp_call(addr)`, that
     runs any math-library entry point with A/X/Y from `fp_a`/`fp_x`/`fp_y`
     (results written back), with ROM bank 4 selected (cc65 programs run
     with ROM bank 0) and the previous bank restored. Errors: the library
     reports overflow, division by zero and "illegal quantity" through
     BASIC's `error`, which begins `JMP (IERROR)` via `$0300` with the
     error number in X; `fp_call` points `$0300` at its own handler for
     the call, which restores the 6502 stack pointer saved before the
     call, and returns the error number (0 if none); the vector and ROM
     bank are restored on both paths. Verified in the emulator: 1/0 comes
     back as an error and the REPL carries on, `$0300` unchanged.
     Measured: 103 bytes of code + 10 of BSS (the 300-500 byte glue
     estimate below assumed per-routine wrappers; those are now just a
     constant and a call each). A temporary test builtin `(fp-test op a b)`
     in `fp.c` (op 0-3 = + - * /; returns the `FOUT` text) is 286 bytes and
     goes away in phase 2 (smoke cases too). Results: 7/2 -> 3.5, 1/3 -> .333333333,
     32767*32767 -> 1.07367629E+09 (9 digits, full 5-byte precision).
     Conventions: `GIVAYF` A = high, Y = low; `MOVFM`, `CONUPK`, `FADD`,
     `FSUB`, `FMULT`, `FDIV` take the memory pointer as A = low, Y = high,
     but `MOVMF` as X = low, Y = high; `FSUB`/`FDIV` compute MEM - FACC and
     MEM / FACC. `FOUT` writes ASCIIZ text at `$0100` with a leading space
     for a positive value, no leading zero (`.333333333`) and E notation
     for large values. Math variables: zero page `$A9-$D3` (cc65 uses
     `$22-$7F`, the KERNAL registers `$02-$21`) and `FPVARS` at
     `$03CA-$03D2` (not golden RAM). Avoid `AYINT`/`GETADR` for range
     checks (they raise errors; convert in C from the packed bytes, or let
     fp_call catch it).
   - Phase 2 done (v0.16.0): float literals and printing. `nt_float`
     (pointer to the extension + packed bytes 0-1) and `nt_floatext`
     (bytes 2-4); `make_float_node()` allocates the extension first and
     roots it; `mark_reachable` steps from a float to its extension.
     `fp.h`/`fp.c`: accumulator operations (`fp_zero`, `fp_mul10`,
     `fp_div10`, `fp_add_small` = FINLOG, `fp_negate`, `fp_load` = MOVFM,
     `fp_store` = MOVMF, `fp_text` = FOUT without the sign space); on the
     X16 each is a `fp_call`, in host builds a C double with the same
     packed format and FOUT's formatting rules (verified: identical text
     for 32 inputs in the emulator). Reader (`read_decimal` in `read.c`):
     digits that fit in 16 bits stay an integer; a '.', an exponent or a
     value too big make a float built digit by digit (FACC*10 + digit,
     then one MUL10/DIV10 per power of ten); `.5` and `-.5` are numbers;
     overflow or an exponent past 99 is "Value out of range"; a number not
     followed by a delimiter (`1.5x`, `1.2.3`, `12abc`) is a syntax error
     (`12abc` used to be a range error). `implode` of all-digit text uses
     the same reader, so `(implode '(9 9 9 9 9))` is the float 99999.
     Printing: FOUT's format (`.1`, `3`, `1.5E-03`, `1.23456789E+09`).
     `fp-test` removed. Sizes: `read_decimal` and its helpers ~560 bytes
     (a first version was 1,190; a zero-page scan pointer via
     `#pragma zpsym` and a shared `is_delim` brought it down), `fp.c` 457
     (still room to shrink), glue 103. Against v0.15.0: PRG 28,616 ->
     29,834; `(free)` 12,229 -> 11,001; new-symbol capacity 371 -> 315.
     Tests: `tests/test-float.c` (35 checks, also under `GC_STRESS`; the
     host test runner links `fp.c` and `-lm`), 7 smoke inputs. Not yet:
     arithmetic (phase 3; `(+ 1.5 1)` is a type error), `eqv?` by value,
     `explode` of a float.
   - Phase 3 done (v0.17.0): arithmetic and comparisons. The integer
     and comparison builtins moved from `builtins.c` to `numbers.c`
     (`numbers.h`), which also builds on the host, so the float tests run
     the real code. `+ - * /` share `arith()`: one pass over the arguments
     checks their types and looks for a float; all-integer arguments take
     the integer path unchanged; a float argument, an inexact division
     (`(/ 7 2)` is 3.5, `(/ 6 2)` stays 3) or an integer overflow redoes
     the whole fold in the accumulator (`fp_op`: FADD/FSUB/FMULT/FDIV,
     which compute MEM op FACC). Division by zero and float overflow are
     "Value out of range". The comparisons compute the sign of prev - cur
     for integers directly and for floats with FCOMP. `eqv?` compares
     floats by their packed bytes; `(eqv? 2 2.0)` is false, `(= 2 2.0)`
     true. Speed: a first version (check_args plus a separate float scan
     plus a function-pointer table) slowed integer code ~3-7%; the single
     pass and a `switch` brought `(f 12)` and the loop benchmarks back to
     v0.16.0's times. Cost of the arithmetic: 627 bytes (`(free)` 11,001
     -> 10,374).
   - Integer overflow promotion (v0.17.0, measured as an experiment and
     kept): `+ - * /` redo an overflowing integer operation in floats
     (`(* 300 300)` is 90000, `(+ 32767 1)` 32768, `(/ -32768 -1)` 32768;
     `(+ 32767 1 -1)` is a float 32767 because the intermediate sum
     overflowed). Cost: none in code (3 bytes less: the range-error exits
     became jumps into the float path) or speed (only an overflowing
     operation takes it). Downsides: integers past 2^32 (4,294,967,296)
     lose exactness (13! prints 6.2270208E+09), and an overflowed value
     beyond 16 bits is a type error later in an integer-only builtin
     rather than a range error at the overflow.
   - Whole floats in integer-only builtins (v0.17.0): `check_args`
     replaces, in the argument list, a float with a whole value that fits
     by the integer (`fp_coerce_int` in `fp.c`, decoding the packed bytes
     with 16-bit operations only). Spec `i`: -32768..32767; new spec `u`
     (unsigned 16-bit; the address arguments of `peek`, `peekw`, `poke`,
     `pokew` (also its value), `vpeek`, `vpoke`, `sys`, `call`):
     -32768..65535, stored as the same 16 bits as hex literals are, so a
     decimal 40000 is the address `$9C40`. A float that isn't whole or
     doesn't fit is "Wrong argument type" (not "Value out of range").
     `abs` takes any number: a float stays a float (ROM ABS), and -32768
     becomes the float 32768. Cost: 263 bytes for the coercion (a first
     version was 389, in `argcheck.c` under `-Oi`; moved to `fp.c`, one
     call site, a bit-at-a-time shift) plus 110 for `u` and `abs`.
     Not done (estimated): `quotient`/`remainder`/`modulo` on whole
     floats beyond 16 bits, e.g. `(remainder 90000 7)` (~200-300 bytes:
     FDIV, INT with a correction for negatives, then the remainder), and
     `explode` of a float (~40-60).
   - Measured, v0.16.0 -> v0.17.0: PRG 29,834 -> 30,839; `(free)` 11,001
     -> 9,996; new-symbol capacity 315 -> 270; `(f 12)` 146 -> 147.
     Tests: `tests/test-float.c` now 95 checks (also under `GC_STRESS`),
     smoke 145 inputs.
   - Zero page: the math library uses `$A9-$D3`; cc65 uses `$22-$3B` here.
   - Reading: avoid `VAL_1` (needs BASIC's zero page). Build the value with
     `ZEROFC`, then `MUL10` + `FINLOG` per digit, `DIV10` per decimal
     place. Printing: `FOUT` writes text at `$0100` (bottom of the 6502
     stack page; safe because the depth guard keeps SP >= `$0140`).
   - Conversions: `GIVAYF` (int16 -> float), `AYINT` (float -> int16),
     `GETADR` (float -> unsigned 16, for addresses > 32767 such as `$9FB5`
     once those read as floats), `FLOATC` (unsigned 16 -> float).
   - Decided: `(/ 7 2)` gives 3.5 (a float when the result isn't an exact
     integer), and a new `(quotient a b)` does integer division. Floats are
     deferred until after some smaller jobs.
   - Then `current-jiffy` (was `jiffies`) can return the full 24-bit count as an exact float.
4. More free space (from a size analysis of v0.4.0; numbers are estimates):
   - ~~`read.c` macros as functions~~ — DONE in v0.8.2 (356 bytes).
   - ~~Drop the 81-byte `linebuf`~~ — DONE in v0.8.2. ~~Shrink `buffer`
     to 256~~ — DONE in v0.11.3.
   - GC root stack — NOT worth shrinking: measured in v0.8.2, the ~144
     estimate only held for plain recursion. Peak root slots at the depth
     limit on the X16: plain `(+ 1 (f ...))` 122 (29 levels), through
     `when` 152 (29), a rest-args lambda around a `when` 175 (28), which
     already exceeds the guard's 168 (192 - 24 headroom). At 144 slots the
     guard would stop at 120: ~23 levels through `when`, ~19 for the last
     shape, to save 96 bytes. Keep 192.
   - `load.c`: drop the drive-status read (~250 bytes) and merge
     `read_line` into the main loop (~400 bytes total); loses the DOS
     message, just "File error".
   - Symbol names in a spare RAM bank: names are only read in `intern`,
     printing, `explode`/`implode` and `char->integer`; a bank switch is one
     store to `$00`. Biggest gain for symbol space.
   - Not worth it: shrinking the 2 KB C stack (~256 bytes, risky); a
     multi-bank node heap (major redesign).
   - Prelude as an external file: saves only ~250 bytes (the text is
     already reclaimed after startup), but removes the size ceiling of
     having it in the PRG. Suggested later: keep a small built-in core and
     load an optional startup file such as `init.l` if present.
5. ~~REPL bug: `(display 1) (+ 1` ran `(display 1)` twice~~ — fixed in
   v0.8.1, see "Later additions".

Testing setup (on any machine):
- Make targets: `make test` (host suites under ASan/UBSan, via
  `tests/run-host.sh`), `make test-stress` (same with `GC_STRESS`; skips
  midgc and depth), `make smoke` (X16 build in the emulator, each pasted
  line of `tests/emu/smoke.in` compared with `tests/emu/smoke.expected`;
  `make smoke-update` rewrites the expected file, so review its diff),
  `make measure` (PRG size, `(free)`, `(f 12)` jiffies, symbol capacity,
  host node blocks after the prelude), `make check` (test + smoke).
  Emulator runs end with `(poweroff)`, or BASIC's `POWEROFF` after a panic.
  `make measure` times `(f 12)` inside one line, which reads ~5 jiffies
  lower than the older three-line method (143 vs 148 in the same run).
- Build: `make` (cc65 from GitHub master; the old Homebrew 2.19 headers had
  STATUS at `$0286`, current is `$0287`).
- Emulator, headless: put the PRG and any `.l` files in a directory, then
  `x16emu -fsroot DIR -bas in.bas -echo -warp`, where `in.bas` has
  `LOAD"X6SCHEME"`, `RUN`, then one input line each. Output arrives on
  stdout; the banner line contains `(exit)`, so filter from there. Pasted
  lines must be under 80 characters. (A pasted backquote works since ISO
  mode, v0.2.0.) Screenshots: add `-gif out.gif,wait` and
  `(poke $9fb5 2)` ... `(poke $9fb5 0)`, then extract the last frame with
  ImageMagick (`magick out.gif -coalesce fr-%03d.png`).
- Host tests (prelude, begin, midgc, callchain, macro, qq, depth, rest):
  see "Testing notes" at the end of this file.
- Benchmark: `(define f (lambda (n) (if (< n 2) n (+ (f (- n 2)) (f (- n 1))))))`
  timed with `(current-jiffy)` (called `(jiffies)` before v0.13.1) around `(f 12)`: 154 jiffies in v0.5.0 (158 with
  32-bit integers), 151 in v0.7.0; `make measure` gives 142 in v0.8.2
  (single-line timing, see above). `(free)` at startup: 10,252 bytes in
  v0.5.0, 11,316 in v0.7.0, 11,747 in v0.8.2.

## Bugs
- [x] 1. Fix `free()` on heap-pool nodes — removed bogus `free(result)` calls from `builtin_add/sub/mul/div/mod/bitwise_and/ior/xor`.
- [x] 2. Fix `define` to bind only in the current frame — `make_binding` now uses `find_local_binding`; only `set!` calls `set_binding` which walks parents.
- [x] 3. Fix `bitwise-not` mapped to wrong function — was pointing to `builtin_bitwise_xor`, now correctly points to `builtin_bitwise_not`.
- [x] 4. Remove duplicate `"call"` registration in `load_builtins`.

## Performance
- [x] 5. Replace `strcasecmp` special-form dispatch in `eval()` with pre-interned symbol pointer comparisons — `eval_init()` interns the 7 special-form names at startup; dispatch is now pointer equality.
- [~] 6. Eliminate `copy_list` in argument evaluation — REVERTED. In-place arg evaluation corrupted stored lambda bodies (parameter symbols got overwritten with first-call values). Replaced with `eval_args()`, which evaluates arguments into a fresh list. This is the correct, non-destructive approach; the per-call allocation is necessary.
- [x] 7. Replace `length(args) != 3` check in `if`-form with direct nil checks — 4 pointer dereferences instead of a list traversal.
- [x] 8. Add `-O` optimization flag to the Makefile.

## Memory
- [x] 9. Implement tail-call optimization (TCO) in `eval` via `goto` loop — `eval` is now an iterative loop; tail positions (`if` branches, last lambda body form, direct closure calls) use `goto top` instead of recursing. The C stack depth is now bounded by non-tail calls only (e.g. evaluating arguments and non-final body forms).

## Later additions
- [x] Multi-line input — reader signals `et_incomplete` on an unclosed expression; REPL keeps prompting (`.. `) and appending lines until the expression is complete. Also removed the `free()`-on-heap-pool bug from `read.c`.
- [x] Fix signed/unsigned char* warnings — `putstr`/`putln` and `symbol_t::string` are now `char *`; zero compiler warnings.
- [x] Fix `(sys ...)` corruption/lockup — replaced the hand-rolled `plp`/`php` inline-asm trampoline with cc65's library `_sys()` from `<6502.h>`. The hand-rolled version had three compounding bugs (`-O` deleting the status setup, stale return flags leaking into the next call, and B/unused status bits corrupting interrupt handling). `_sys()` is the proven mechanism cc65's own runtime uses. Removed the now-unused `jump_t` type and `sys_*` globals.

- [x] Zero-heap builtins — builtins no longer consume node-heap blocks. The function pointer is stored on the interned symbol (`symbol_t.builtin`) instead of as an environment binding. `eval` resolves an operator by checking the environment first (so users can still shadow), then the symbol's builtin. Builtin names are registered from a `const` table (program/ROM space) via `intern_builtin`, which stores the literal name without `strdup`. Reclaimed ~150 nodes of the 1024-block heap; adding builtins is now near-free in heap terms.
- [x] Declarative arg checking — new `argcheck.c`/`.h` provides `check_args(args, spec)` with a compact spec string ("i"=int, "s"=symbol, "p"=pair, "a"=any, "?x"=optional, "*x"=variadic). Replaces the repeated nilp()/type boilerplate. ALL builtins converted. Also collapsed the five comparison ops into one `compare()` and the three bitwise fold ops into one `bitwise()`, saving program space. Only custom validation left inline is range checking (e.g. color 0-15, peek/poke addresses) and the sys 5-arg cap.

- [x] Baked-in prelude — library functions written in Scheme (`prelude.l`), compiled to a C string (`prelude.c`, generated by `mkprelude.sh` via a Makefile rule) and evaluated at startup by `run_prelude()` (`prelude_run.c`). A prelude load failure is fatal (clear message + exit). Starter set: not, zero?/positive?/negative?, inc/dec/abs, the caar/cadr/caddr + first/second/third accessors, reverse, append, map, filter, foldl/foldr, list-ref, member. Verified end-to-end with a host-native test (`tests/test-prelude.c` + `tests/host-builtins.c`, built with -DHEAP_HOSTED): 25/25 pass.
- [x] Widen parser position to uint16_t and rename `index`->`pos` — removes the 255-char buffer limit (helps both the prelude and multi-line REPL input) and avoids colliding with the POSIX index() symbol on hosted builds.
- [x] Make heap base overridable (`-DHEAP_HOSTED`) — lets the interpreter core build and run natively for testing, instead of only on the cx16 fixed $A000 address.

- [x] `begin` special form — `(begin e1..eN)` evaluates forms in order, returns the last; `(begin)` => nil. TCO-safe (last form is a tail call via goto top). Pre-interned symbol, zero node-heap. Verified host-side (tests/test-begin.c, 9/9). Enables sequencing side effects inside single-expression contexts like `if` branches.
- [x] Multi-line input fixes — (1) `read_list` no longer clobbers the child's `et_incomplete` with `et_syntax`; (2) REPL re-inits the parser on the full accumulated buffer each continuation instead of the fragile in-place resume (removed dead `extend_parser`); (3) fixed a NULL deref in `read_list` when a nested sub-read returned incomplete.

- [x] Mid-expression GC (fixes OOM during a single call) — make_node now runs an emergency collection when the heap is exhausted, instead of panicking immediately. Added a GC root set in heap.c: a base root (global env, set by the REPL via gc_set_base), a current-env slot kept current by eval (gc_set_cur_env), and a push/pop root stack (gc_push_root/gc_pop_root) that eval_args, the closure-apply path, and builtin calls use to protect live-but-not-yet-env-reachable nodes. eval was split into a thin eval() wrapper (saves/sets/restores the current-env root) around eval_inner. Verified: tests/test-midgc.c churns thousands of transient nodes inside ONE expression (far exceeding the 1024-block heap) and survives; prelude/begin suites still pass.

- [x] GC-rooting hardening (fixes '(...) corruption and callsys/rect crash) — the mid-expression GC exposed several "live node held across an allocating call, not reachable from a root" hazards:
    * reader apostrophe path and read_list (build pairs with cons so slots are initialized; root partial structure across recursive reads).
    * eval's active call-frame chain: because of lexical scoping a callee frame does NOT chain to its caller's frame, so a deeply-allocating first body form (e.g. callsys's (args! params)) could get the CALLER's frame swept. Fixed by having eval() push each invocation's env onto the GC root stack (whole chain rooted), and apply_closure set gc_cur_env to the new frame before/between body forms. Found with AddressSanitizer. Regression test: tests/test-callchain.c (real prelude rect/callsys/call + churn, clean under ASan).

- [x] 5-byte heap blocks — `block_t` is now just a `node_t` (5 bytes); `next` and `marked` are gone. The mark bit is `0x40` in the type byte, free blocks have type `nt_free` (`0x20`) and are linked through their unused `value.pair.car`. Sweep is a single linear pass over the allocated region (`[fresh, heap_end)`), clearing marks and freeing unmarked blocks together, so `heap_top`, the per-block list and `unmark_all` are removed. The allocation index is a pointer to avoid multiplying by 5. `HEAP_SIZE` is 1638 blocks (8192/5) instead of 1024. Host tests (midgc, callchain, begin, prelude) pass under ASan; midgc also under UBSan; after prelude load the host test shows 1525 free blocks (was 911). cx16 build compiles and `sizeof(block_t)==5` was checked, but not yet run in the emulator. Counts quoted in earlier entries (1024 blocks, ~121/560 free) predate this change.
- [x] Compiler flags / static locals (v0.0.3) — Makefile now builds with `-Oi` (inlining). `#pragma static-locals(on)` is enabled in `environment.c`, `argcheck.c`, `lists.c` (except recursive `pnhelper`) and `heap.c` (except recursive `mark_reachable`), keeping locals off cc65's software stack. Measured on the X16: `(fib 12)` 294 -> 199 jiffies and a 300-deep tail loop 291 -> 191 jiffies, about 32% faster, for ~3.5 KB more code. Do not add recursive functions to files where the pragma is on. `-Oirs` and `-Oir` gave the same timing as `-Oi`; `--inline-stdfuncs` is not a cl65 option and made no difference via `-Wc`. Building with `-DNDEBUG` (to drop the asserts in `mark_reachable`) made every REPL line print "Syntax error"; reverted at the time. Explained and fixed in v0.1.5: see the `init_io` entry under Known bugs.
- [~] Global-value cache on symbols (`symbol_t.gbind` pointing at the global binding pair) — tried and ROLLED BACK. Correct, but only ~8% faster on calls to prelude functions and ~1% on `fib` (the user function sits at the head of the global alist anyway), so not worth the extra state and the `remove_binding` invalidation. Idea 1 under "Further ideas" is therefore low value.
- [x] Version number (v0.0.5) — `version.txt` holds the fallback version; the Makefile takes the version from `git describe --tags --always --dirty` (leading `v` stripped, e.g. `0.1.1` or `0.1.1-2-gabc1234-dirty`), falling back to `version.txt` when there is no git. It is passed to the compiler as `-DX6_VERSION`, shown in the banner, and returned by the new `(version)` builtin as a list `(major minor patch)` (since v0.11.1, as a symbol such as `|0.11.1|`). A `.version` stamp file forces a rebuild when only the version changes. `make version` prints it and `make snapshot` copies the executable to `x6scheme-<version>`. Update `version.txt` when tagging, or builds without git report the wrong version.
- [x] Compound operators (v0.1.0) — `((lambda (x) ...) 5)` and other pair-valued operators now work: the operator is evaluated first. Previously this gave "Syntax error". A closure or builtin that is not otherwise referenced (anonymous lambda, value spliced into a macro expansion) is rooted for GC while its arguments are evaluated, and via a per-invocation "keep" root while its body runs.
- [x] Macros (v0.1.0) — `(defmacro name (formals...) body...)` creates an `nt_macro` node (same layout as a closure; GC marks it like one; prints as `<macro>`). A call binds the formals to the UNEVALUATED argument forms, evaluates the body in a fresh frame, then evaluates the resulting expansion in the caller's env as a tail call. GC hardening came with it: `make_binding`, `make_closure_node`, the REPL and `run_prelude` now root their intermediates, new `gc_root_mark`/`gc_root_reset` let `eval` restore the root stack on error returns, and a `GC_STRESS` build option collects before every allocation to expose unrooted nodes. `prelude.l` was reindented. Tests: `tests/test-macro.c`; the existing host tests were updated.
- [x] Quasiquote and gensym (v0.1.1) — the reader accepts `` ` ``, `,` and `,@` (expanding to `quasiquote`, `unquote`, `unquote-splicing`; shared helper `read_prefixed` also handles `'`). `quasiquote` is a special form, `qq_expand` in `eval.c`: unchanged template structure is shared rather than copied, a trailing `,@` list is shared, and dotted tails like `` `(a . ,e) `` work. Nested quasiquote is not tracked (an inner one evaluates at the outer level). New `(gensym)` builtin returns a fresh uninterned symbol for macro temporaries. Tests: `tests/test-qq.c`.
- [x] `explode` / `implode` (v0.1.2) — Lisp 1.5-style, in lieu of strings. A "character" is a one-character symbol, as with `integer->char`. `(explode 'abc)` => `(a b c)`; an integer explodes by its decimal text, `(explode -5)` => `(- |5|)`. `(implode LIST)` concatenates the names of symbols and the decimal text of integers; a result that spells a decimal integer is returned as an integer (`(+ 1 (implode (explode 41)))` => 42), otherwise an interned symbol; `(implode nil)` => nil. Type error for a non-list or nested list; range error past 127 characters or 9 digits. The text buffer is static (see the large-auto-array bug below). Verified in the emulator, within the symbol-memory limit below.
- [x] `#t` evaluates to itself — the truth value is a symbol named `#t`, but only `true` was bound to it, so typing `#t` was "Undefined symbol". `load_builtins` now binds `#t` to itself.
- [x] `display` and `newline` (v0.1.7) — `(display x)` prints for humans: symbols as raw names (no `|...|` quoting or verbatim prefix), no newline. `display_node()` in `lists.c` reuses the printer with a flag. `nonstdio.c` tracks whether the cursor is at column 0 (`fresh_line()`); printable characters clear the flag, CR and clear-screen set it, other control codes (colors) leave it. The REPL calls `fresh_line()` before printing a result or error, so output and the result don't run together.
- [x] Unspecified value and `void` (v0.1.8) — `unspecified` is a single static node of type `nt_unspecified` (in `lists.c`, like `nil`); the REPL doesn't print it, it counts as true, and it prints as `#<void>` inside a list. `display`, `write-char`, `newline` and `color` return it, and `puts` in the prelude ends with `(void)`. `(void arg...)` evaluates its args and returns it. `mark_reachable` skips it, because marking sets a bit in the type byte and no sweep would clear it on a static node. `write-char` used to return its character code. `color` had no return statement at all (cc65 returned whatever was in the registers); a clang `-Wreturn-type` pass found no other missing returns.
- [x] ISO mode (v0.2.0) — `init_io()` sends `$0F`, so the keyboard returns ASCII/ISO-8859-15 and the screen shows it; `|`, `` ` ``, `\` and lowercase now arrive as their ASCII codes. `charset.h` (included by `types.h` and `nonstdio.h`, outside their guards, since `#pragma charmap` is per file) switches cc65's literals to ASCII via `ascii_charmap.h`, except `'\n'` stays CR. `read.c` and `symbol.c` use their own ASCII tests instead of cc65's PETSCII `<ctype.h>`; `find_symbol` uses `strcmp` only (cc65's `strcasecmp` folds PETSCII case). The KERNAL color codes are unchanged in ISO mode; `colors[9]` was fixed from 249 to 149.
- [x] `if` without an else part (v0.2.1) — `(if test then)` returns the unspecified value when test is false.
- [x] Rest parameters (v0.3.0) — formals may be dotted, `(a b . rest)`, or a bare symbol, `args`; the tail symbol is bound to the remaining arguments. One helper, `bind_formals` in `eval.c`, replaces the three binding loops (`expand_macro`, `apply_closure`, `apply`). `apply` now also roots its args and frame while binding. `when` and `unless` are prelude macros: ``(defmacro when (c . body) `(if ,c (begin ,@body)))`` and `unless` with `(void)` in the true branch. Tests: `tests/test-rest.c` (also passes under `GC_STRESS`).
- [x] `load` (v0.4.0) — `(load 'name)` reads device 8 (SD card, or `-fsroot` in the emulator) line by line and evaluates each top-level form in the global env as soon as it's complete, keeping only the unfinished form in a 1 KB buffer that's allocated only during the load. Lines may be longer than 80 characters (load reads the disk channel, not the screen editor); the limit is 1,022 pending characters, the unfinished form plus the line being read, so even one line of many small forms fails past that, with "Form too long" and the line number (checked in v0.11.3 with a 314- and a 1,114-character line). LF or CR line ends; nested loads up to 4 deep; returns unspecified. A missing file prints the DOS status (e.g. `62, FILE NOT FOUND,00,00`) and "File error" (new `et_io`); an error inside the file prints `In NAME, line N:` before the error. `read.c` gained `parser_save`/`parser_restore`, because load runs in the middle of the REPL's parse. `clear_status()` in `nonstdio.c` resets ST after file I/O, otherwise the stale EOF bit would end keyboard input. `gc_get_base()` gives load the global env. It uses cc65's thin `cbm_k_*` KERNAL wrappers, not stdio: of the 2,078 bytes added, the library part is ~160 bytes; the rest is `load.c` (1,169) and `read.c` growth (661). (`load.o` is 11 KB on disk, but that's relocation, line info and names; only 1,169 bytes reach the PRG.)
- [x] Reader: dots, comments, line breaks (v0.4.0) — `.` is the dotted-pair marker only when whitespace follows it, so `fizzbuzz.l`, `a.b` and `...` are symbols, and a stray `(. a)` is a syntax error; a symbol named exactly `.` prints as `|.|`. `;` starts a comment to end of line. CR and LF are whitespace, and REPL continuation lines are joined with a newline (not a space) so a comment doesn't swallow the next line.
- [x] 16-bit integers (v0.5.0) — `integer_t` is `int16_t` (`types.h`, with `INTEGER_MIN`/`INTEGER_MAX`); nodes stay 5 bytes. cc65's 32-bit runtime is no longer linked. PRG 31,294 -> 29,777 bytes; `(free)` at startup 8,783 -> 10,252; `(f 12)` 158 -> 154 jiffies. Overflow is "Value out of range" (`int_add`/`int_sub`/`int_mul`/`int_div`/`int_mod` in `builtins.c`, 16-bit operations only), as are division by zero and `(/ -32768 -1)`. Decimal literals must fit; hex/binary literals may use all 16 bits and wrap (`$9FB5` reads as -24651); `peek`/`poke`/`sys`/`call` treat addresses as unsigned. `putlong` became `putint`, and `int_to_text()` in `nonstdio.c` replaces `ltoa`. The REPL now reports reader errors other than syntax (a too-big literal used to print nothing). API changes: `(vpeek addr [bank])` and `(vpoke addr value [bank])` with `bank` (0/1) as VRAM bit 16, writing the VERA registers directly; `jiffies` returns the low 15 bits (wraps ~9 min); `peekw` of a value >= `$8000` is negative. Bugs fixed along the way: `abs`, `lsb` and `msb` read an uninitialized variable; `poke`/`pokew`/`vpoke` returned the old value by overwriting their argument node (which could be a literal in a function body); `sys` built its result list without GC roots. `arithmetic-shift` now keeps the sign on right shifts (`-1` stays `-1`) and range-checks left shifts.
- [x] `implode-symbol` (v0.5.0) — like `implode`, but always returns a symbol, even if it looks like a number: `(implode-symbol '(9 9 9 9 9))` is the same symbol as typing `|99999|`. The empty list gives the empty-named symbol `||` (`implode` gives nil). Both share `implode_text()`; `implode` parses numbers with the reader's `read_integer` (saving and restoring the parser state), so the range rules match typed numbers.
- [x] `eq?` / `eqv?` (v0.6.0) — `builtin_eqp`, registered under both names; the numeric `=` is the existing `builtin_eq`. Pairs, closures and macros compare by identity, integers and builtins by value. Tested in the emulator, including symbols from `implode-symbol` vs typed `|99999|` and arity errors. Since v0.7.0 symbols compare by node identity too (see below).
- [x] One node per symbol (v0.7.0) — each `symbol_t` embeds the one node that stands for it; `make_symbol_node`, the reader, `explode` and `gensym` return `symbol_node(s)` instead of allocating, so a mention of a symbol costs no node-heap block. The node doesn't point back at its symbol: `sym_of(node)` subtracts the node's fixed offset inside `symbol_t`, and the node's 4-byte payload holds the former `symbol_t` fields `builtin`, `needs_pipes` and `bound` (`symflags_t`; accessors `sym_builtin`, `sym_needs_pipes`, `sym_bound`, `sym_name`). `symbol_t` is 9 bytes on the 6502 (was 8; a compile-time check in `symbol.c` enforces 9). The node union no longer has a `symbol` member. Environment lookups compare symbol nodes by pointer, and `eq?` lost its symbol case. GC: `mark_reachable` marks only nodes inside the heap's address range, which skips symbol nodes, `nil` and `unspecified` (replaces the `head == unspecified` test). Every `nt_symbol` node must be embedded in a `symbol_t`; host builds panic on `make_node(nt_symbol)`. Measured: node blocks free after the prelude (host) 964 -> 1,196; `(free)` at startup 10,001 -> 11,316 bytes; new symbols before "out of symbol memory" 296 -> 280 (test: `(implode-symbol (cons 's (explode n)))` for n = 1, 2, ...); PRG 30,084 -> 29,946 bytes; `(f 12)` 151 jiffies. A first version that embedded the node next to the old fields (13-byte `symbol_t`, with a back-pointer) gave the same node-heap gain but only 205 symbols, so the fields were moved into the node payload. Host suites pass under ASan/UBSan, six of them also under `GC_STRESS` (midgc and depth are too slow there); emulator smoke test of symbols, `|...|` names, `eq?`, `gensym`, `explode`/`implode`, a gensym macro and `map` correct.
- [x] Test and measurement scripts (v0.8.0) — `make test`, `test-stress`, `smoke`, `smoke-update`, `measure` and `check`; see "Testing setup". `(poweroff)` (v0.7.1) ends emulator runs.
- [x] REPL re-ran completed forms (v0.8.1) — with a complete form followed by an unfinished one on a line, e.g. `(display 1) (+ 1`, the REPL re-parsed the whole buffer once the second form was finished, so `(display 1)` ran again. It now keeps only the unfinished form before reading the continuation line, as `load` does, and the `.. ` prompt starts on a fresh line after output. Smoke cases catch it (with the old REPL, `once` printed twice and a `set!` ran twice).
- [x] Arity reported before type (v0.8.1) — `check_args` notes a type mismatch and keeps walking, so `(car 1 2)` is "Wrong number of arguments" (was "Wrong argument type"); `(car 5)` is still a type error.
- [x] `(cls)` (v0.8.1) — prelude: clears the screen.
- [x] Reader macros as functions, no `linebuf` (v0.8.2) — `isspace` (renamed `is_space`) and `is_dot_token` in `read.c` are functions instead of macros expanded at each use (356 bytes of code). The REPL reads the first line straight into `buffer` and strips a paste-back `>` in place, dropping the 81-byte `linebuf`. Measured: PRG 29,954 -> 29,595; `(free)` 11,307 -> 11,747; new-symbol capacity 279 -> 299; `(f 12)` unchanged at 142. The GC root stack was measured and left at 192 (see item 4 at the top).
- [x] `and`, `or`, `cond` (v0.9.0) — special forms in `eval.c`. `and` stops at the first nil and returns nil, `or` at the first true value and returns it; otherwise both return the last value, as a tail call; `(and)` is `#t`, `(or)` nil. `cond` takes `(test body...)`, `(else body...)` and test-only `(test)` clauses (returns the test's value); no match returns the unspecified value, like `when`; no `=>`. A chosen clause's body runs through `begin`'s loop (`goto sequence`), so the last form is a tail call. Tests are evaluated with plain `eval()`, not the inlined `EVAL`, to save code. First written as prelude macros, then compared (X16, emulator): macros cost 168 node blocks all session (host: 1,196 -> 1,028 free after the prelude) and expand on every use; `or` also allocated a closure per use (a `gensym` temporary was ruled out: it costs symbol memory on every expansion). Special forms cost 695 bytes of code (1,040 before sharing `begin`'s loop and using plain `eval()`), which comes out of main RAM. Measured, v0.8.2 -> macros -> special forms: `(free)` 11,759 -> 10,370 -> 11,027; new-symbol capacity 300 -> 291 -> 262; node blocks 1,196 -> 1,028 -> 1,196; `(f 12)` 142 -> 148 -> 143 jiffies; a 500-iteration loop through a 3-clause `cond` 2,058 -> 171 jiffies, through `or`/`and` 1,196 -> 171. Tests: 25 cases in `tests/test-prelude.c` (short-circuiting, return values, empty forms, single evaluation of `or`'s first argument, no variable capture, tail calls through each form; also under `GC_STRESS`), 7 smoke inputs. The host test builtins gained `eq?`, `void` and a `#t` binding.
- [x] `quotient`, `remainder`, `modulo` (v0.9.1) — R7RS integer division, each taking exactly two integers. `(quotient a b)` truncates toward zero (shares `int_div` with `/`, so division by zero and `(quotient -32768 -1)` are "Value out of range"); it is the same as `/` on two integers today, but once floats exist `/` returns a float for an inexact result (decided: `(/ 7 2)` => 3.5) and `quotient` stays integer. `remainder` takes the sign of the first argument (`(remainder -7 2)` => -1); it replaces `mod`, which took two or more arguments and folded them. `modulo` takes the sign of the second (`(modulo -7 2)` => 1). The three share a helper, `int_op2`. `even?` in the prelude and `fizzbuzz.l` now use `remainder`. Not added: R7RS `floor-quotient` (the floor-division partner of `modulo`) and the `truncate-`/`floor-` long names. Also removed the stale Stretch item about allocation in the prelude helpers `args!`/`arg!`/`r!`: those were replaced by C builtins (`r!` is still a builtin) when the register routines moved out of the prelude.
- [x] Displacing macros (v0.10.0) — the first time a macro call is evaluated, its expansion overwrites the call form in place (the call's cons cell gets the expansion's car and cdr; an atom expansion becomes `(begin atom)`), so each use site is expanded once, as if macros were expanded at compile time. `eval` runs on the original code cells (lambda bodies included), so the rewrite persists. Consequences: an expansion must depend only on the argument forms; redefining a macro doesn't change code that has already run; `gensym` runs once per use site (no longer a symbol-memory leak in loops); each expanded use site keeps its expansion (a little more live heap). The expansion needs no extra GC root once displaced, since it is part of code that is already rooted. Cost: 105 bytes of code (a first version with two inlined `KEEP` roots was 182). Measured, 500-iteration loops on the X16, jiffies, without -> with: a `let` macro (1 binding) 1,230 -> 209 (hand-written `lambda`: 207); 3 bindings 2,411 -> 262; `when` 297 -> 144 (plain `if`: 140); `cond` written as a macro 1,864 -> 196 (special form: 184); `or` as a macro 732 -> 258 (special form: 138; the macro still makes a closure per use). Tests: 21 checks in `tests/test-macro.c` (expansion count per site, atom expansion, macro expanding to a macro, expansions sharing the argument list, a macro call inside a template, `gensym` once per site, redefinition); 5 of them fail without displacement; all pass under `GC_STRESS`.
- [x] `let` (v0.11.0) — a one-line prelude macro, ``(defmacro let (bindings . body) `((lambda ,(map car bindings) ,@body) ,@(map cadr bindings)))``: inits evaluated in the enclosing environment, body forms in order, last one a tail call. With displacing macros it runs at hand-written-`lambda` speed after the first use (500-iteration loop: 209 jiffies vs 207). Cost: 25 node blocks all session (host: 1,196 -> 1,171 free after the prelude), about two symbols. A special form was prototyped too (158 jiffies, but ~380 bytes of main RAM) and not used. Not yet: named `let`, `let*`, `letrec`. Tests: 10 cases in `tests/test-prelude.c` (also under `GC_STRESS`), 2 smoke inputs. Measured (untagged build): `(free)` 10,531; new-symbol capacity 247; `(f 12)` 144 jiffies.
- [x] `nth` and `textio.l` fixes (v0.11.1) — prelude `(nth n list)`, 0-based, Common Lisp argument order (R7RS `list-ref` takes the list first), nil past the end; 26 node blocks. `textio.l`: `bell` calls `write-char` (was the nonexistent `write-character`); `get-cursor` returns `(row column)` and `screen-size` `(columns rows)` as two-element lists (were a pair and a doubly nested list), both rewritten with `let`; `get-row`/`get-column` unchanged. `color`/`color2` work now that `nth` exists. The smoke test loads `textio.l` last (it redefines `color`) and checks `nth`, `plot`/`get-cursor`/`get-row`/`get-column`, `screen-size`, `width`/`height`. Note: the X16 screen editor reads input lines back from the screen, so after `plot` moves the cursor onto a row with old text, the next input line includes that text; the plot smoke tests clear the screen after reading the position.
- [x] Fewer builtins (v0.11.1) — removed `clear` (the prelude's `(cls)` does the same), `color` (now only in `textio.l`, which must be loaded; the banner writes its PETSCII color codes 144, 1, 5 directly) and the unregistered `builtin_total_symbol_size` (with `total_symbol_size()` in `symbol.c`, used only by it). `abs` stays a builtin (range-checked: `(abs -32768)` is "Value out of range") and the prelude's shadowing `(def abs ...)` is gone. `(version)` returns the version as a symbol, e.g. `|0.11.1|` (it was a list `(major minor patch)` built by a 342-byte parser); a library `split` built on `explode` can extract the parts. Measured against the build with `nth`: PRG 30,745 -> 30,040; `(free)` 10,333 -> 11,129; new-symbol capacity 246 -> 277; node blocks after the prelude 1,145 -> 1,163. Per-function code sizes: compile with `cl65 -c -t cx16 -I. -O -l builtins.lst builtins.c` and subtract each `.proc` address from its `.endproc`. Candidates still to move into loadable files (sizes as of v0.11.0): the graphics builtins (~900 bytes) and register helpers (~600) (both done in v0.14.0, `graphics.l`), `vpeek`/`vpoke` (~310), `lsb`/`msb` (~90).
- [x] `list-ref`, with `nth` on top (v0.11.2) — the prelude's list indexing is now R7RS `(list-ref list k)` (0-based, nil past the end, tail-recursive); `(nth n list)` is a one-line function calling it with the arguments swapped, for Common Lisp habits. `nth` was briefly a macro, but a function can be passed to `map`/`apply` and evaluates its arguments left to right; both cost about the same heap. Together 10 node blocks more than v0.11.1's `nth` alone (host: 1,163 -> 1,153 free after the prelude). Tests: `list-ref` directly (including index 499 of a 500-element list) and `nth` inside a lambda, also under `GC_STRESS`; one smoke input.
- [x] 256-byte REPL buffer (v0.11.3) — `buffer` in `repl.c` is 256 bytes (was 640), about three full 80-column lines per entry including continuation lines; longer code belongs in a file. 256 is also the most `getline` can fill, since it counts in a byte (passing 640 could already wrap the count). An entry that doesn't fit now gives "Input too long" and is dropped: `getline` reads and discards the rest of a line that doesn't fit and sets `getline_too_long`, and the REPL also stops when continuation lines leave no room. Before, the rest of a cut-off line came back as the next input line. Smoke cases: a 3-line entry that fits, a 4-line one that doesn't, then a normal entry. Net: `(free)` +262 bytes (384 of BSS, less 121 bytes of code for the overflow handling); new-symbol capacity 276 -> 287.
- [x] Special-form tag (v0.11.3) — the symbol flags byte (formerly `needs_pipes`, now `flags`: `SYM_PIPES` = 1, `SYM_SPECIAL` = 2) marks the 13 names (11 since v0.13.0) `eval_inner` dispatches on (`eval_init` interns them through `special()`). An ordinary call tests that bit and jumps straight to the named-call code instead of comparing the operator against every special-form name; special forms still go through the comparison chain (a `switch` would change more code for little gain). `symbol_t` stays 9 bytes. Cost: 73 bytes of code (a first version setting each flag separately was 239). Measured: `(f 12)` 144 -> 140 jiffies; 500-iteration loops 2-4 jiffies faster across the board; new-symbol capacity 287 -> 284.
- [x] Function shorthand for `define`/`def` (v0.12.0) — `(define (name . formals) body...)` means `(define name (lambda formals body...))`, as in R7RS, so `(define (f a . rest) ...)` and `(define (f . args) ...)` take rest parameters. It returns the name, like the plain form. Inside a body it binds in the local frame. Errors: no body or three arguments to the plain form is "Wrong number of arguments"; a non-symbol name is "Wrong argument type" (checked before `make_binding`, which would otherwise write through a non-symbol). Cost: 153 bytes of code in `eval.c` (170 before sharing the name check between the two forms). Measured: new-symbol capacity 284 -> 277; `(f 12)` unchanged at 140. Tests: 18 cases in `tests/test-prelude.c` (also under `GC_STRESS`), 4 smoke inputs.
- [x] `define` only, `lambda` only (v0.13.0) — removed the special-form aliases `def` (for `define`) and `&` (for `lambda`). They existed so a definition typed at the REPL would fit on one 80-column line; with the `define` function shorthand, `load`, and multi-line input they aren't needed. `def` and `&` are now ordinary symbols ("Undefined symbol" unless you define them). All `.l` files, the smoke and measurement inputs and the C test strings use `define` (111 replacements) and `lambda`, and the `.l` files use the `(define (name . formals) body...)` shorthand for function definitions (55 of 56; `tests/emu/smoke.l` keeps one long-form definition on purpose). Entries above written before v0.13.0 still say `def`. No change in the prelude's heap use (1,153 free blocks); the PRG is smaller because the prelude text is shorter.
- [x] `current-jiffy` and `jiffies-per-second` (v0.13.1) — `jiffies` renamed to the R7RS `current-jiffy` (still the low 15 bits of the 60 Hz clock); new builtin `(jiffies-per-second)` returns 60. A prelude function `(define (jiffies-per-second) 60)` was measured too: about the same cost (builtin: 56 bytes of main RAM, no heap; prelude: ~63 bytes less `(free)`, 6 node blocks, one more symbol slot), so it is a builtin next to `current-jiffy`. `tests/emu/measure.in` uses the new name. The rename breaks code calling `(jiffies)`; it counts as part of the v0.13.0 breaking release, delayed.
- [x] Symbol string builtins (v0.19.2) — `(symbol-length sym)` (strlen of the name; no list built), `(symbol-append sym ...)` (joins names like R7RS `string-append`; integers by their decimal text, as in `implode-symbol`; `(symbol-append)` is `||`) and `(subsymbol sym start [end])` (like R7RS `substring`; `end` defaults to the length; needs 0 <= start <= end <= length, else "Value out of range"). Symbols only (`(symbol-length 5)` is a type error). `symbol-append` reuses `implode-symbol`'s loop, now split out as `join_names` so it takes the argument list directly (29 bytes). `subsymbol` was 305 bytes; walking the argument list once and checking the indexes as unsigned (a negative one becomes huge, so two comparisons cover all cases) brought it to 258; static locals didn't help. Measured, v0.19.1 -> all three: PRG 29,809 -> 30,210; `(free)` 12,704 -> 12,276; new-symbol capacity 523 -> 492; `(f 12)` 141 unchanged. 17 smoke inputs. Not added (candidates, ~70-150 bytes each): `symbol-ref`, `symbol-index` (with `subsymbol`, enough for `split`), `symbol-upcase`/`symbol-downcase`.
- [x] Reader buffer overflow on long symbol names (v0.19.2) — `read_symbol` stopped copying at 80 characters but then wrote its NUL at `copy[80]`, one past the end of the stack buffer, and the rest of a longer name was read back as a second symbol. It now reads the whole name, stores up to 79 characters, and makes a longer name "Value out of range". Test: `tests/test-rest.c` reads 78- to 82-character names and an 84-character `|...|` name (ASan reports the overflow on the old code).

## Known bugs / TODO
- [x] NULL write on symbol-memory exhaustion (v0.1.2) — `new_symbol` and `gensym` didn't check `malloc`/`strdup`. On failure they wrote through NULL to `$0000`, which on the X16 is the RAM-bank register, so the node heap at `$A000` was switched out: garbage lists, then "Undefined symbol" with an empty name on every later line. `symbol.c` now allocates via `sym_alloc`/`sym_strdup`, which `panic("out of symbol memory")` instead. Still fatal, but no longer silent corruption.
- [~] Symbol memory is nearly full at startup — symbols live in the cc65 C heap, between the end of BSS (`$8F3E` in v0.1.2) and the 2K C stack (`$9700`): ~1,986 bytes, mostly used by builtin and prelude names. A fresh v0.1.2 session fit only ~5 new symbols, so `def`, `explode`, `gensym` and the reader all hit the limit quickly. Options: (1) bump-allocate symbols in golden RAM `$0400-$07FF`; (2) `-O` instead of `-Oi` (~3.5 KB back, ~20% slower); (3) keep the prelude source text out of main RAM; (4) a dedicated RAM bank for symbols (biggest, but names must be bank-switched since the node heap uses the same `$A000` window). (3) and (1) are done (entries below): a fresh session now fits ~116 new symbols. Still a hard limit for a much larger prelude, see the TODO below.
- [x] Reclaim prelude text (v0.1.3) — `run_prelude` hands each form's consumed text to the C heap with cc65's `_heapadd` as soon as the form is read (the parser only moves forward and the reader copies names, so the text before the parse position is dead). Released in pieces of >= 32 bytes plus the remainder; cc65 merges adjacent free blocks. All 1,399 bytes of prelude text become symbol space, and load-time cost is one form's text. cc65 only (`#ifdef __CC65__`). Fresh-session capacity: 6 -> 42 new symbols. Limitation: the text still occupies main RAM in the PRG image, so it shrinks the C heap available at startup (builtins are interned before it can be reclaimed).
- [x] Golden-RAM symbol arena (v0.1.5) — `sym_alloc` in `symbol.c` bump-allocates symbol structs and names in `$0400-$07FF` (free for programs per the X16 memory map; unused by the cc65 cx16 config), falling back to `malloc` when the 1 KB is full. No per-block overhead. Host builds use `malloc` only, so ASan still sees symbol allocations. `(free)` now includes the arena's remaining bytes (`sym_arena_avail()`): 5599 -> 6227 bytes at startup. Fresh-session capacity: 42 -> ~116 new symbols (321 after the code-size work below). Nothing else in the project may use `$0400-$07FF`.
- [ ] Much larger prelude — load the prelude from a file into a spare RAM bank at startup and parse it a form at a time through a small main-RAM buffer, so its text costs no main RAM. Needs bank switching around the copy (the node heap uses the same `$A000` window) and the file must ship with the PRG. The node heap (1,638 blocks) holds the definitions all session and becomes the next limit.
- [x] GC root stack overflow broke `(fib 12)` (v0.1.5) — symptoms: `(f 11)`/`(f 12)` gave "Undefined symbol: n" or "Wrong argument type", for user and prelude fib alike, depending on what had been allocated before. Cause: `MAX_GC_ROOTS` was 32, each level of non-tail recursion pushes ~4 roots (`(f n)` needs ~6+4n), and `gc_push_root` silently stopped protecting roots past the limit. The first emergency GC in the deep part then swept live call frames. Fix: `MAX_GC_ROOTS` is 192 (in `heap.h`), and overflow now panics instead of leaving a root unprotected. Regression test: `tests/test-depth.c` (crashes on the v0.1.4 core).
- [x] Recursion depth guard (v0.1.5) — `eval()` returns the new `et_depth` error, printed "Recursion too deep", instead of crashing. It checks three resources: the GC root stack (stops `EVAL_ROOT_HEADROOM` = 24 slots short of the limit), the 6502 hardware stack (stops with < `$40` bytes left; read via `tsx`), and the 2K C stack (stops with < 256 bytes left, using the address of a local against the linker's `__HIMEM__`/`__STACKSIZE__`). On the X16 the hardware stack binds first: the limit is 28 levels of non-tail recursion (`(d 28)` ok, `(d 29)` refused). Previously ~30-40 levels dropped into the machine-language monitor. The C-stack and hardware-stack checks are cc65-only; host builds have the root check. `tests/test-callchain.c` used `(burn 60)`, beyond any real limit; it now gets the same heap churn from a tail loop of `(burn 20)` calls and passes, also under `-DGC_STRESS`.
- [x] `init_io()` was never called (v0.1.5) — LOAD leaves the KERNAL status byte ST with the EOF bit (`$40`) set, and `chrin()` treats that as end of input, so `getline` returned after one character and every line was a "Syntax error". `init_io()` (clears ST at `$0287`) existed in `nonstdio.c` but nothing called it; it worked by accident because cc65's stdio startup code, pulled in by `assert` and `debug.c`, cleared ST. This is the v0.0.3 `-DNDEBUG` mystery. `main()` now calls `init_io()` first. Note: the locally installed cc65 2.19 headers put STATUS at `$0286`; current cc65 and ROMs use `$0287`, which is what `init_io` writes.
- [x] Code size for symbol room (v0.1.5) — (1) `debug.c` (vsnprintf to the emulator debug port, called by nothing) is linked into `DEBUG` builds only; (2) the one `assert` in `mark_reachable` was removed (it could never fire usefully, since the mark bit already stops cycles), which drops cc65's whole printf family; (3) the Makefile compiles per file: `-Oi` for the hot path (`eval.c environment.c heap.c lists.c argcheck.c`, the `HOT` list), `-O` for the rest. Every object depends on all headers and `.version`. Measured on the X16, from the v0.1.5 baseline with the root-stack fix: PRG 34,353 -> 29,915 bytes; `(free)` at startup 6,227 -> 10,511 bytes; fresh-session capacity 96 -> 321 new symbols; `(f 12)` 158 jiffies and `(g 300)` 152 jiffies, unchanged.
- Emulator testing notes: before ISO mode (v0.2.0), text pasted with `x16emu -bas` didn't deliver the backquote (the reader received PETSCII `$C0`); in ISO mode it arrives as ASCII and works. Pasted lines longer than 80 characters are cut by the screen editor and give "Syntax error"; split them across lines.
- [x] REPL echoed the prompt but evaluated nothing (cc65 V2.18, after 522503b) — `main()` had `char buffer[640]` and `char linebuf[81]` as locals. With the large frame, `strcpy(buffer, linebuf)` left `buffer` empty, so the parser saw an empty string. Both buffers are now `static` in `repl.c`, which also frees ~720 bytes of the 2K C stack used by `eval()`. Found by running the PRG headless: `x16emu -fsroot . -bas in.bas -echo -warp`, where `in.bas` has `LOAD"X6SCHEME"`, `RUN`, then the input lines. Avoid large auto arrays in cc65 code.
- [x] builtin_pokew word-value range (fixed by user) — now handles full word values instead of byte-range.

- [x] Prelude outgrew the heap (OOM during load) — the prelude had grown to 40 defs whose LIVE footprint (~990/1024 blocks) exhausted the heap on the last form. Not a leak; per-form GC works. Factored frame/rect/ring/oval into a shared draw4 helper + thin wrappers, and trimmed list-ref/member/foldr/cadddr. Now loads with ~121 blocks free. (Updated tests/test-prelude.c to drop the trimmed functions.)

- [x] Moved register/call/graphics routines to zero-heap C builtins — r, r@, r!, call, callsys, screen, gr, frame, rect, ring, oval, line are now in builtins.c instead of the prelude. They poke the KERNAL param words at zero-page 2,4,6,... (register N = 2+2N) and invoke via _sys, with no node-heap cost and no arg! per-element recursion. Prelude live footprint dropped ~903 -> ~464 blocks (560 free vs 121). The old builtin_call (addr/axyp/regs form) and builtin_screen_mode were removed; `call` now means (call ADDR ARGLIST). Fill is passed as carry (flags bit 0) to the GRAPH routine, matching the old callsys preg=fill. NOTE: graphics builtins are cx16-only (#ifdef __CX16__) and can't be unit-tested on the host; verified by ABI review against the old prelude + clean cx16 build. test-callchain.c rewritten to reproduce the GC-rooting hazard with pure Scheme (no moved builtins); passes under ASan.
  draw_rect ($ff2f/$ff35) ABI confirmed by user: x/y/w/h in r0..r3, corner radius in r4 (currently ignored by the KERNAL — so we leave r4 unset, harmless), fill = carry flag. If corner radius is ever implemented, zero or expose r4 explicitly.

## Stretch
- [ ] 10. Hash the symbol intern table — replace the O(n) linked-list scan in `intern()` with a fixed-size open-addressing hash table.
- [x] `when`/`unless` (v0.3.0, prelude macros) and `and`/`or`/`cond` (v0.9.0, special forms in `eval.c`; see "Later additions").
- [ ] Run the 5-byte-block build in the emulator over a longer session. The original note said only a compile and a `sizeof(block_t)==5` check were done; the later emulator runs of the macro/quasiquote work are not recorded here.
- [x] Partial inlining in `eval.c` (v0.13.4) — `eval.c` is compiled with `-O` instead of `-Oi`, and its hot functions (`eval`, `eval_atom`, `eval_args`, `call_fn`, `apply_builtin`, `bind_formals`, `eval_inner`) are wrapped in `#pragma codesize(push, 200)` / `#pragma codesize(pop)`, the setting `-Oi` uses. Macro expansion, quasiquote, `apply` and initialization use the default. Measured (X16): `eval.o` code 8,612 -> 7,804 bytes; `(free)` 11,218 -> 12,026; new-symbol capacity 278 -> 314; `(f 12)` 140 jiffies either way, loop benchmarks within a jiffy. Other variants measured: helpers only at 200 (`eval_inner` at the default) frees 2,149 bytes (375 symbols) but is ~3-4% slower (`(f 12)` 145); `eval_inner` only, 1,100 bytes, ~5% slower; plain `-O` for the whole file, 2,441 bytes (389 symbols), 7-10% slower (`(f 12)` 153). Not yet tried: the same per-function treatment for the other `-Oi` files (`environment.c`, `heap.c`, `lists.c`, `argcheck.c`).
- [x] `let*` (v0.19.0) — a prelude macro, ``(defmacro let* (b . body) (if (nil? b) `(begin ,@body) `(let (,(car b)) (let* ,(cdr b) ,@body))))``: nested lets, one per binding, so each init sees the earlier ones. 37 node blocks (a version stopping at the last binding with `or`, so that `(let* () ...)` opens a scope as in R7RS, was 47). Difference from R7RS: `(let* () body...)` is `(begin body...)`, so a `define` directly in its body defines in the enclosing scope. At run time each binding is a closure call (displacement expands each use site once). Tests: 10 prelude-suite cases (also under `GC_STRESS`), 2 smoke inputs.
- [x] No malloc/free (v0.18.0) — `symbol.c` allocates main RAM itself: symbols are bump-allocated from golden RAM `$0400-$07FF`, then from the prelude text as `run_prelude` consumes it (`mem_reclaim`, replacing `_heapadd`), then from the bottom of the gap between the end of BSS (`__BSS_RUN__ + __BSS_SIZE__`) and the bottom of the C stack (`__HIMEM__ - __STACKSIZE__`); `load` takes its 1 KB buffer from the top of the gap (`mem_take_top`) and gives it back afterwards (`mem_give_top`; loads nest, so last taken, first given). `(free)` adds `mem_avail()` (all three areas) to the node heap. cc65's `malloc`, `free`, `_heapadd`, `_heapmaxavail` are no longer linked (855 bytes). Host builds still use `malloc` for symbols (ASan). Checked in the emulator: nested loads, ten loads in a row leave `(free)` unchanged, a missing file, and "Not enough memory to load" with symbol memory nearly full. Measured: PRG 30,763 -> 30,112; `(free)` 10,512 -> 12,467; new-symbol capacity 267 -> 492, far more than the code saved, because malloc kept a header on each of the two allocations per symbol (struct and name).
- [x] `vpeek`, `vpoke`, `lsb`, `msb` in `graphics.l` (v0.18.0) — the C versions are gone (`vera_bank`, `vera_select` too). `(vpeek addr)` and `(vpoke addr value)` take one 17-bit VRAM address, 0-131071 (addresses above 65535 are floats; a negative integer is a bank-0 address `$8000-$FFFF`, as with `peek`); they set VERA data port 0 through its registers (`$9F20` word, `$9F22` bank bit, `$9F23` data, ADDRSEL in `$9F25`). Past 131071 is "Value out of range", raised by `pokew` (its word can't hold addr - 65536). Before: `(vpeek addr [bank])` with a separate bank argument. `lsb`/`msb` are `bitwise-and`/`arithmetic-shift`. With this, a whole float too big for an `i` or `u` argument is "Value out of range" (was "Wrong argument type"; a fraction still is), e.g. `(peek 65536)`. PRG 30,112 -> 29,712; `(free)` 12,467 -> 12,902; new-symbol capacity 492 -> 524; loading `graphics.l` now takes 2,016 bytes of `(free)` (was 1,130). Hex literals still stop at `$FFFF`, so VRAM addresses above it are written in decimal.
- [x] Prelude heap trims and shared small integers (v0.17.1) — (A1) `fib` (53 node blocks; `fib.l` has one) and a leftover `(define before (free))` removed from the prelude; (A2) `first`, `second`, `third`, `rest` are aliases, `(define first car)` etc., 2-3 blocks each instead of 8; (A3) `make_integer_node` returns one shared static node for each value -1..15 (`small_ints` in `types.c`, 85 bytes of main RAM; `integer` is now the first union member so the table can be initialized statically), so such literals and results take no heap block. Sharing requires that nothing change an integer node after making it: `bitwise` and the host test builtins that accumulated into their result node now accumulate in a local. Measured: prelude heap 610 -> 522 blocks (host: 1,021 -> 1,109 free after the prelude); `(free)` 9,996 -> 10,512; new-symbol capacity 270 -> 267; `(f 12)` 147 -> 141 jiffies and the loop benchmarks 3-6% faster (fewer allocations, fewer collections). Per-form prelude costs now (blocks): `do` 58, `let` 48, `filter` 36, `loop-expansion` 33, `map` and `foldl` 25, `reverse` and `list-ref` 24, `append` 23, `unless` 19, `do-step` 18, `when` 17, `poweroff` and `cls` 12, one-line helpers 9-12, aliases 2-3. `tests/test-depth.c` defines its own `fib`.
- [x] Named `let`, `do`, `symbol?`, `pair?` (v0.15.0) — new builtins `symbol?` and `pair?` (one shared type test). Prelude: `loop-expansion`, a function both macros call while expanding, builds `(((lambda () (define (name var ...) body ...) name)) init ...)`: the inner lambda defines the loop procedure in its own frame and returns it, and the outer call evaluates the inits in the caller's environment, so (as R7RS requires) they don't see the loop name. Named let is a branch of the `let` macro, taken when the first argument is a symbol. `(do ((var init step) ...) (test result ...) command ...)` names its loop procedure with a `gensym` (once per use site, thanks to displacement); `do-step` supplies `var` for a variable without a step; no result forms gives the unspecified value. Speed (X16, 500 iterations): hand-written recursion 130 jiffies, named let 136, `do` 141. Cost: 132 node blocks all session (56 for `loop-expansion` and the named-let branch, 76 for `do` and `do-step`; host: 1,153 -> 1,021 free after the prelude); `(free)` 13,525 -> 12,229; new-symbol capacity 390 -> 371; `(f 12)` 140 -> 146 jiffies, probably from more frequent GC with less free heap. Options considered and not taken: `do` in a loadable library; C special forms (no heap, but several hundred bytes of main RAM); smaller expansions (e.g. `do` via named let). Tests: 18 prelude-suite cases (also under `GC_STRESS`), 3 smoke inputs. The prelude suite's `list-ref` test now walks a 300-element list (500 no longer fit in the heap alongside the larger prelude).
- [x] `graphics.l` (v0.14.0) — the register and graphics builtins `r`, `r@`, `r!`, `callsys`, `screen`, `gr`, `frame`, `rect`, `ring`, `oval` and `line` moved out of `builtins.c` into a loadable library, `(load 'graphics.l)`, which costs nothing until loaded (1,130 bytes of `(free)` once loaded). `call` stays a builtin, extended: `(call ADDR [WORDS [A [X [Y [FLAGS]]]]])` stores WORDS in r0, r1, ... and calls ADDR with those CPU registers, returning nil without building a result list (unlike `sys`); at most 16 words (r15 is at `$20`, cc65's zero page starts at `$22`), "Value out of range" past that. `sys` and `call` share `cpu_regs()` for the A/X/Y/flags bytes. `callsys` is now an alias for `call`. Verified by drawing every shape plus `call`/`callsys` in the emulator and comparing the final GIF frame (`-gif out.gif,wait`, `(poke $9fb5 2)` ... `(poke $9fb5 0)`, last frame): pixel-identical to the C builtins. PRG 29,445 -> 27,980 bytes; `(free)` 12,060 -> 13,525; new-symbol capacity 316 -> 390; `(f 12)` unchanged at 140. Drawing is slower than in C: 100 filled rectangles 46 -> 112 jiffies and 100 lines 42 -> 98, including about 28 jiffies of loop. Steps measured on the way (rectangles/lines): straight port through `r!` and `sys` 420/341; constant register addresses 218/140; `call` instead of `sys` 171/98; each shape with its own body instead of a shared `draw4` 112/98. Smoke: 13 new inputs (registers, `call` and its errors, every shape after `(gr)`).
- [x] `time.l` — a library with `(current-date)`: the KERNAL's `clock_get_date_time` (`$FF50`) as a list `(year month day hour minute second)`, a naive local time (lists stand in for records). The smoke test loads it with the emulator's `-rtc` option (the clock otherwise reads 2000-01-01 00:00:00) and checks the shape and ranges of the result (`date-ok?` in `tests/emu/smoke.l`). `tests/emu/lib.sh` takes extra emulator options in `EMU_FLAGS`. Since v0.19.5 it also has `(time thunk)`, which calls thunk and returns the jiffies it took, masked to 15 bits with `(bitwise-and d $7fff)` so one wrap of `current-jiffy` (every 32,768 jiffies, about 9 minutes) is corrected (`(modulo d 32768)` would fail: 32768 reads as a float). Moved from `fizzbuzz.l`; not in the prelude, so it costs nothing until loaded. `make measure` keeps its inline timing so its numbers stay comparable.
- [ ] `current-second` (waits for floats) — R7RS: an inexact number of seconds since 1970-01-01 TAI. Plan: take `(current-date)` from `time.l` (`(year month day hour minute second)` from the KERNAL's `clock_get_date_time` at `$FF50`, registers r0-r2), convert the date to days since 1970-01-01 with Howard Hinnant's days-from-civil algorithm, then `days * 86400 + hour * 3600 + minute * 60 + second`, plus 37 (TAI - UTC since 2017; correct as long as the clock isn't set to before then). The X16 clock is a naive local time with no zone or daylight-saving information, so it is treated as UTC. Blocked by 16-bit integers: the timestamp (~1.76e9), seconds in a day (86,399) and Hinnant's intermediate day-of-era value (up to 146,096) are all out of range. The decided float format (full 5-byte, two nodes; see item 3) resolves whole seconds; a 4-byte float would only resolve the timestamp to 128 seconds.
- [x] `split` — `(split sym sep)` in a new library, `strings.l`: the pieces of sym's name between occurrences of the one-character symbol sep, built on `explode` and `implode` (no builtin, so no main RAM). A piece that spells an integer is that integer, so `(split (version) '|.|)` gives `(0 19 5)`; other pieces are symbols (`implode` doesn't make floats, so `1.5` stays `|1.5|`); an empty piece is `||` (`(split '|a,,b| '|,|)` is `(a || b)`). 6 smoke inputs (smoke.sh now also copies `strings.l`), plus one for `time`.
- [ ] Node heap filled by loaded libraries (measured after v0.19.5; a "permanent region" prototype for the GC is in progress) — `(f 12)` slows from 141 jiffies to 175 with `time.l`, `fizzbuzz.l` and `textio.l` loaded, and to 336 with `graphics.l` as well. Not operator lookup: `sym_bound` already skips the environment walk for builtins that were never bound, and `time`'s own overhead is about 1 jiffy. It is the GC: a collection runs only when the heap is exhausted, marks every live node and sweeps all 1,638 blocks. An instrumented build (count and free blocks after each collection, written to `$0400`, which is the start of the symbol arena; harmless for that run, but use another address next time) gave, during `(f 12)`: `time.l` only 4 collections, 918 blocks free after each (720 live); plus `fizzbuzz.l`/`textio.l` 9 collections, 427 free; plus `graphics.l` 37 collections, 101 free (1,537 live, so a program has ~100 blocks of working space). About 6-7 jiffies per collection at that size. Library code (closure bodies as lists of 5-byte pairs, plus macro expansions displaced into them) is the main heap cost.
- [x] `version.txt` updated to match the latest tag (0.1.2). Consider generating it from the tag in a release step so it can't drift again.

## Notes
- Prelude functions live in the node heap for the whole session (unlike C
  builtins, which are now zero-heap). Keep the prelude lean. Short-circuit
  forms (and/or/cond/when/unless) are NOT in the prelude because a plain
  lambda evaluates all args eagerly; they would need to be special forms or
  a macro facility. (Macros now exist, v0.1.0, so they can be added as
  prelude macros.)

## Performance pass 2 (eval hot path)
Measured on the X16: `(fib 10)` went from 207 to 120 jiffies after items A-C.

- [x] A. `symbol_t.bound` flag — set by `make_binding`. If a symbol has never been bound, `find_binding`/`eval` skip the environment walk, so unshadowed builtin calls are O(1). `find_binding` is now iterative instead of recursive. (Chosen over a per-symbol global value slot because that would require the GC to mark every symbol's slot; still an option, see below.)
- [x] B. Removed `listp(expr)` from the top of `eval_inner`. `eval_args` detects improper arg lists as it walks; `if` type-checks each cell; `quote/define/set!/lambda/begin` call `listp(args)` on their own args only.
- [x] C. `eval_atom` + `EVAL(x, env)` macro: symbols and self-evaluating atoms skip the `eval()` wrapper (root pushes, cur_env save/restore) in `eval_args`, `if` condition, `define`, `set!`, `begin`, and non-final closure body forms.
- [x] `set!` with a non-symbol target now returns `et_type` (previously dereferenced it as a symbol).

### Further ideas, ranked by expected payoff
1. Global value slot in `symbol_t`, so calls to user/prelude functions are O(1) too (they still scan the global alist). Requires GC to mark the slots (`gc()`, `gc_collect_roots()`), and a way to identify the global env (parent is nil).
2. ~~5-byte heap blocks~~ — DONE, see the "5-byte heap blocks" entry above.
3. Frame layout `(parent formals . values)`: the evaluated arg list becomes the value list, so a call costs ~n+2 blocks instead of ~1+3n. `define` inside a body needs a small extra alist.
4. Cache small integers (about -16..255) to avoid allocating a node per arithmetic result. Consider `int16_t` instead of `long` if 32-bit ints are not needed.
5. ~~Compiler flags~~ — DONE (`-Oi` plus static locals), see "Compiler flags / static locals". Do NOT use `-Cl` globally: eval is recursive.
6. ~~Special-form tag~~ — DONE in v0.11.3 as a flag bit (no `switch`), see "Later additions".
7. Hash the symbol table (helps read/prelude load only).

### Testing notes
- Host tests (prelude, begin, midgc, callchain, macro, qq, depth, rest) build with gcc/clang and `-fsanitize=address -DHEAP_HOSTED -I. -Itests`, linking `eval.c environment.c heap.c lists.c read.c symbol.c types.c prelude.c prelude_run.c argcheck.c` plus the test file. `test-prelude.c` and `test-depth.c` also need `tests/host-builtins.c`. Add `-DGC_STRESS` to collect before every allocation (slow; fine for callchain, too slow for deep fib). The other tests define their own `panic`, so don't link `panic.c` with them.
- At the time of this pass, `make x6scheme` failed in the old checkout at `builtins.c(106)` with an undefined `__heapmaxavail`. It was unrelated to these changes.
