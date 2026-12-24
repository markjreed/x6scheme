#!/bin/sh
# Print the resource figures tracked in TASKS.md for each release:
#   PRG size, (free) at startup, (f 12) timing, new-symbol capacity
#   (X16 build, in the emulator), and node blocks free after the prelude
#   loads (host build; the X16 node count isn't directly observable).
# Run from the repository root after building x6scheme (make measure does).

. tests/emu/lib.sh
mkdir -p "$EMU_OUT"

# Run 1: free memory at startup, then the fib benchmark.
emu_run measure tests/emu/measure.in '(poweroff)' || exit 1
emu_transcript measure tests/emu/measure.in > "$EMU_OUT/measure.txt"
# The 1st and 3rd inputs' results; see measure.in.
free=$(awk '/^=> /{n++; if (n==1) print $2}' "$EMU_OUT/measure.txt")
fib=$(awk '/^=> /{n++; if (n==3) print $2}' "$EMU_OUT/measure.txt")

# Run 2: create symbols until symbol memory runs out. That panics back to
# BASIC, so this run ends with BASIC's POWEROFF instead of (poweroff).
emu_run symcap tests/emu/symcap.in POWEROFF tests/emu/symcap.scm || exit 1
syms=$(grep -a -B1 'out of symbol memory' "$EMU_OUT/symcap.raw" | head -1 | tr -d '\r')

# Host: node blocks free after the prelude (printed by test-prelude).
blocks=$(sh tests/run-host.sh prelude > /dev/null; \
         grep -a 'node blocks free after prelude' tests/build/prelude.out | awk '{print $3}')

echo "PRG size:                    $(wc -c < x6scheme | tr -d ' ') bytes"
echo "(free) at startup:           ${free:-?} bytes"
echo "(f 12):                      ${fib:-?} jiffies"
echo "new symbols before panic:    ${syms:-?}"
echo "node blocks free after prelude (host): ${blocks:-?}"
