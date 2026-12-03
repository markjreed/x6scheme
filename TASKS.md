# x6scheme Fix Tasks

## Current state and next steps (read this first)

State as of v0.9.0, on `main` (`short-integers` merged after v0.9.0):
- v0.6.0 added `(eq? a b)`, also registered as `eqv?` (`builtin_eqp`).
- v0.7.0 has one node per symbol; v0.7.1 `(poweroff)`; v0.8.0 the test
  and measurement make targets; v0.8.1 the REPL and arity fixes and
  `(cls)`; v0.8.2 memory work from item 4; v0.9.0 `and`/`or`/`cond` as
  special forms (entries under "Later additions"). `version.txt` and
  `.version` say 0.9.0.

Under discussion, not started (item 1, one node per symbol, is done in
v0.7.0; item 5 in v0.8.1; parts of item 4 in v0.8.2):
2. `equal?` (recursive structural compare). Needed once there are
   `member`/`assoc`-style list functions. `eq?` and `eqv?` can stay the
   same function until floats exist; then `eqv?` must also require the same
   type (`(eqv? 2 2.0)` is false) while `=` compares numerically.
3. Floats (agreed plan, after the 16-bit integer step, which is done):
   - New type, e.g. `nt_float`. Integers stay 16-bit; overflow promotes to
     float instead of the current range error (the `int_add`/`int_sub`/
     `int_mul`/`int_div` helpers in `builtins.c` are where to do it).
   - Use the X16 ROM math library (ROM bank 4; jump table at `$FE00+`; set
     `$01` = 4 around calls and restore). It works on 5-byte packed
     Microsoft-format floats (40 bits, ~9 digits). Store only the top 4
     bytes in the node (exponent + 24-bit mantissa, ~7 digits, like IEEE
     single) so nodes stay 5 bytes; unpack into a 5-byte temp with a zero
     low byte before each call. Full precision would need 6-byte nodes and
     cut the heap to 1,365 blocks.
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
   - Then `jiffies` can return the full 24-bit count as an exact float.
4. More free space (from a size analysis of v0.4.0; numbers are estimates):
   - ~~`read.c` macros as functions~~ — DONE in v0.8.2 (356 bytes).
   - ~~Drop the 81-byte `linebuf`~~ — DONE in v0.8.2. Still open: shrink
     `buffer` in `repl.c` from 640 to ~256 now that long code can go in
     files (~380 bytes of BSS).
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
- Benchmark: `(def f (lambda (n) (if (< n 2) n (+ (f (- n 2)) (f (- n 1))))))`
  timed with `(jiffies)` around `(f 12)`: 154 jiffies in v0.5.0 (158 with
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
- [x] Version number (v0.0.5) — `version.txt` holds the fallback version; the Makefile takes the version from `git describe --tags --always --dirty` (leading `v` stripped, e.g. `0.1.1` or `0.1.1-2-gabc1234-dirty`), falling back to `version.txt` when there is no git. It is passed to the compiler as `-DX6_VERSION`, shown in the banner, and returned by the new `(version)` builtin as a list `(major minor patch)`. A `.version` stamp file forces a rebuild when only the version changes. `make version` prints it and `make snapshot` copies the executable to `x6scheme-<version>`. Update `version.txt` when tagging, or builds without git report the wrong version.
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
- [x] `load` (v0.4.0) — `(load 'name)` reads device 8 (SD card, or `-fsroot` in the emulator) line by line and evaluates each top-level form in the global env as soon as it's complete, keeping only the unfinished form in a 1 KB buffer that's allocated only during the load. LF or CR line ends; nested loads up to 4 deep; returns unspecified. A missing file prints the DOS status (e.g. `62, FILE NOT FOUND,00,00`) and "File error" (new `et_io`); an error inside the file prints `In NAME, line N:` before the error. `read.c` gained `parser_save`/`parser_restore`, because load runs in the middle of the REPL's parse. `clear_status()` in `nonstdio.c` resets ST after file I/O, otherwise the stale EOF bit would end keyboard input. `gc_get_base()` gives load the global env. It uses cc65's thin `cbm_k_*` KERNAL wrappers, not stdio: of the 2,078 bytes added, the library part is ~160 bytes; the rest is `load.c` (1,169) and `read.c` growth (661). (`load.o` is 11 KB on disk, but that's relocation, line info and names; only 1,169 bytes reach the PRG.)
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
6. One-byte `special` tag on `symbol_t` and a `switch` for special-form dispatch (replaces 8 pointer compares on every plain call).
7. Hash the symbol table (helps read/prelude load only).

### Testing notes
- Host tests (prelude, begin, midgc, callchain, macro, qq, depth, rest) build with gcc/clang and `-fsanitize=address -DHEAP_HOSTED -I. -Itests`, linking `eval.c environment.c heap.c lists.c read.c symbol.c types.c prelude.c prelude_run.c argcheck.c` plus the test file. `test-prelude.c` and `test-depth.c` also need `tests/host-builtins.c`. Add `-DGC_STRESS` to collect before every allocation (slow; fine for callchain, too slow for deep fib). The other tests define their own `panic`, so don't link `panic.c` with them.
- At the time of this pass, `make x6scheme` failed in the old checkout at `builtins.c(106)` with an undefined `__heapmaxavail`. It was unrelated to these changes.
