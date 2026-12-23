#!/bin/sh
# Build and run the host-native test suites (interpreter core compiled with
# -DHEAP_HOSTED, under AddressSanitizer and UndefinedBehaviorSanitizer).
#
# usage: tests/run-host.sh [-s] [suite ...]
#   -s     stress mode: build with -DGC_STRESS (a full GC before every
#          allocation, so any unrooted live node is freed at once)
#   suite  names like "prelude" for tests/test-prelude.c; default: all
#          (stress default: all except midgc and depth, which take too long)
#
# Prints one line per suite; exits 1 if any suite fails. Full output of
# each suite is in tests/build/<suite>[-stress].out.
# Run from the repository root (the Makefile's test targets do).

CC=${CC:-cc}
CORE="eval.c environment.c lists.c read.c symbol.c types.c heap.c argcheck.c prelude.c prelude_run.c fp.c numbers.c page.c"
ALL="prelude begin midgc callchain macro qq depth rest float math page perm"
STRESS_DEFAULT="prelude begin macro qq rest callchain float math page perm"

stress=
if [ "$1" = "-s" ]; then
  stress=1
  shift
fi
if [ $# -gt 0 ]; then
  suites="$*"
elif [ -n "$stress" ]; then
  suites=$STRESS_DEFAULT
else
  suites=$ALL
fi

mkdir -p tests/build
failed=0
for t in $suites; do
  extra=
  case $t in
    prelude|depth|math|page) extra=tests/host-builtins.c ;;
  esac
  if [ -n "$stress" ]; then
    flags=-DGC_STRESS
    name=$t-stress
  else
    flags=
    name=$t
  fi
  exe=tests/build/$name
  out=tests/build/$name.out
  if ! $CC -g -O1 -fsanitize=address,undefined -w -DHEAP_HOSTED $flags \
       -I. -Itests tests/test-$t.c $extra $CORE -lm -o "$exe" 2> "$out"; then
    echo "BUILD FAIL  $name (see $out)"
    failed=1
    continue
  fi
  if "$exe" > "$out" 2>&1; then
    echo "pass        $name"
  else
    echo "FAIL        $name (see $out)"
    grep -a '^FAIL\|PANIC\|SUMMARY\|runtime error' "$out" | head -5 | sed 's/^/              /'
    failed=1
  fi
done
exit $failed
