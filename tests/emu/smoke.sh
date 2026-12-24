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
# current-date always reads 2000-01-01 00:00:00), so time.scm reads a real
# clock. Only the shape of the date is checked, not its value.
EMU_FLAGS="-rtc $EMU_FLAGS"
# Two sessions: smoke.in with the libraries loaded one after another, and
# smoke-math.in (floats phase 4, deep nesting) in a fresh one: smoke.in
# leaves no main RAM for another load's buffer.
emu_run smoke tests/emu/smoke.in '(poweroff)' tests/emu/smoke.scm tests/emu/long.scm textio.scm time.scm \
  strings.scm graphics.scm || exit 1
emu_run smoke-math tests/emu/smoke-math.in '(poweroff)' math.scm lists.scm \
  tests/emu/deep.scm || exit 1
emu_transcript smoke tests/emu/smoke.in > "$EMU_OUT/smoke.actual"
emu_transcript smoke-math tests/emu/smoke-math.in > "$EMU_OUT/smoke-math.actual"
if [ "$1" = "-u" ]; then
  cp "$EMU_OUT/smoke.actual" tests/emu/smoke.expected
  cp "$EMU_OUT/smoke-math.actual" tests/emu/smoke-math.expected
  echo "updated tests/emu/smoke.expected and smoke-math.expected"
  exit 0
fi
status=0
for name in smoke smoke-math; do
  diff -u tests/emu/$name.expected "$EMU_OUT/$name.actual" || status=1
done
if [ $status = 0 ]; then
  echo "pass        emulator smoke test ($(cat tests/emu/smoke.expected tests/emu/smoke-math.expected | grep -vc '^=>') inputs)"
else
  echo "FAIL        emulator smoke test (raw output: $EMU_OUT/smoke.raw, smoke-math.raw)"
  exit 1
fi
