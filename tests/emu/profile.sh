#!/bin/sh
# Profile the X16 build in the emulator: which functions the CPU spends its
# time in while running some REPL input.
#
# usage: tests/emu/profile.sh [WORK [SETUP]]
#   WORK   REPL lines to profile (default tests/emu/profile.in: (f 12) x5)
#   SETUP  lines run first in both runs, e.g. definitions
#          (default tests/emu/profile-setup.in: defines f)
#   PROFILE_FILES  extra files (e.g. .scm sources) to put next to the PRG
#   PROFILE_TOP    how many functions to list (default 40)
# Run from the repository root (make profile does). Needs gawk.
#
# Method: x16emu -memorystats counts every memory access. Reads at CODE
# addresses are instruction fetches, so their counts rank where the time
# goes (bytes fetched, not cycles, but close enough to compare functions).
# Two runs, SETUP alone and SETUP + WORK; the difference is WORK's.
# Addresses are mapped to functions with a debug-information build
# (PROFILE=1 in the Makefile: the same code plus x6scheme.dbg, with every C
# function's start and size, statics included) and its label file for the
# assembly routines. Names without a leading "_" are cc65 runtime routines
# (pushax and friends: mostly the software stack).
#
# The statistics file is only written when the emulator's main loop ends
# normally. SMC power-off ((poweroff) or BASIC's POWEROFF) skips that, so
# each run ends with SIGTERM to that emulator process (SDL turns it into a
# quit) once its output shows a marker line.
. tests/emu/lib.sh
work=${1:-tests/emu/profile.in}
setup=${2:-tests/emu/profile-setup.in}
top=${PROFILE_TOP:-40}
if ! command -v gawk > /dev/null 2>&1; then
  echo "profile.sh needs gawk (strtonum, asorti)" >&2
  exit 1
fi
dir=$EMU_OUT/profile
build=$dir/build
rm -rf "$dir"
mkdir -p "$build"

# Debug-information build, in its own directory so its objects don't mix
# with the normal ones. Same version string as the normal build.
cp *.c *.h *.s prelude.scm mkprelude.sh Makefile version.txt "$build/"
version=$(make -s version)
if ! (cd "$build" && make -s PROFILE=1 VERSION="$version" x6scheme > build.log 2>&1); then
  echo "profile build failed (see $build/build.log)" >&2
  exit 1
fi
if [ -f x6scheme ] && ! cmp -s x6scheme "$build/x6scheme"; then
  echo "note: the profiled PRG differs from ./x6scheme (rebuild with make?)" >&2
fi

# One emulator run with memory statistics: run_stats NAME INPUT...
run_stats() {
  name=$1
  shift
  root=$dir/$name.fsroot
  mkdir -p "$root"
  cp "$build/x6scheme" "$root/X6SCHEME"
  for f in $PROFILE_FILES; do cp "$f" "$root/"; done
  {
    echo 'LOAD"X6SCHEME"'
    echo 'RUN'
    cat "$@" | grep -v '^;' | sed 's/^\.\. //'
    echo "'profile-done"
  } > "$dir/$name.bas"
  "$X16EMU" -memorystats "$dir/$name.txt" -fsroot "$root" -bas "$dir/$name.bas" \
    -echo -warp > "$dir/$name.raw" 2>&1 &
  pid=$!
  i=0
  while ! grep -aq '^profile-done' "$dir/$name.raw"; do
    i=$((i + 1))
    if [ $i -gt "$EMU_TIMEOUT" ] || ! kill -0 $pid 2> /dev/null; then
      echo "profile: run $name didn't finish (see $dir/$name.raw)" >&2
      kill -TERM $pid 2> /dev/null
      return 1
    fi
    sleep 1
  done
  kill -TERM $pid
  wait $pid 2> /dev/null
  if ! grep -aq '(exit)' "$dir/$name.raw" || [ ! -s "$dir/$name.txt" ]; then
    echo "profile: run $name didn't start or wrote no statistics" \
         "(see $dir/$name.raw)" >&2
    return 1
  fi
}
run_stats base "$setup" || exit 1
run_stats work "$setup" "$work" || exit 1

gawk -v top="$top" -f tests/emu/profile.gawk \
  "$build/x6scheme.dbg" "$build/x6scheme.lbl" "$dir/base.txt" "$dir/work.txt" \
  | tee "$dir/profile.txt"
