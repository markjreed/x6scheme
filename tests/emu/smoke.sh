#!/bin/sh
# Emulator smoke test: run the real X16 build headless, paste the lines in
# tests/emu/smoke.in, and compare each input's output against
# tests/emu/smoke.expected.
#
# usage: tests/emu/smoke.sh [-u]
#   -u  update smoke.expected from this run (review the diff before
#       committing it!)
# Run from the repository root after building x6scheme (make smoke does).

. tests/emu/lib.sh
mkdir -p "$EMU_OUT"

# -rtc: the emulator's clock starts at the host's local time (without it,
# current-date always reads 2000-01-01 00:00:00), so time.l reads a real
# clock. Only the shape of the date is checked, not its value.
EMU_FLAGS="-rtc $EMU_FLAGS"
emu_run smoke tests/emu/smoke.in '(poweroff)' tests/emu/smoke.l textio.l time.l \
  strings.l graphics.l || exit 1
emu_transcript smoke tests/emu/smoke.in > "$EMU_OUT/smoke.actual"

if [ "$1" = "-u" ]; then
  cp "$EMU_OUT/smoke.actual" tests/emu/smoke.expected
  echo "updated tests/emu/smoke.expected"
  exit 0
fi
if diff -u tests/emu/smoke.expected "$EMU_OUT/smoke.actual"; then
  echo "pass        emulator smoke test ($(grep -vc '^=>' tests/emu/smoke.expected) inputs)"
else
  echo "FAIL        emulator smoke test (raw output: $EMU_OUT/smoke.raw)"
  exit 1
fi
