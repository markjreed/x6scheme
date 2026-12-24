# Version: taken from git when available (the nearest tag, plus a commit count
# and hash if HEAD is past it, plus "-dirty" for uncommitted changes), e.g.
# "0.0.3" or "0.0.3-2-gabc1234-dirty". Without git (e.g. a source tarball) it
# falls back to the contents of version.txt. Keep version.txt equal to the
# latest release tag.
VERSION := $(shell git describe --tags --always --dirty 2>/dev/null | sed 's/^v//')
ifeq ($(VERSION),)
VERSION := $(shell cat version.txt)
endif

# debug.c (emulator debug-port output via vsnprintf) is linked into DEBUG
# builds only: nothing else calls it, and it drags in cc65's printf code,
# about 1.6 KB plus a 256-byte buffer.
SOURCES = repl.c builtins.c argcheck.c chomp.c environment.c eval.c lists.c read.c symbol.c types.c heap.c panic.c nonstdio.c prelude.c prelude_run.c load.c fp.c numbers.c page.c $(if $(DEBUG),debug.c)
ASM = fpglue.s rootglue.s pageglue.s
OBJECTS = $(SOURCES:.c=.o) $(ASM:.s=.o)

# The eval hot path gets -Oi (inlining: faster, larger); everything else gets
# -O, since code size comes straight out of the C heap that holds symbols.
# eval.c is compiled with -O, but marks its hot functions with
# #pragma codesize(push, 200), which is what -Oi sets: same speed, 808 bytes
# smaller than -Oi for the whole file.
HOT = environment.c heap.c lists.c argcheck.c
# PROFILE=1 (used by tests/emu/profile.sh, in a separate build directory)
# adds debug information: the same code, plus x6scheme.dbg (each function's
# address and size, statics included) and x6scheme.lbl (all labels).
CFLAGS = -t cx16 -I. $(if $(DEBUG),-DDEBUG=1) $(if $(PROFILE),-g) '-DX6_VERSION="$(VERSION)"'

PROFILE_LDFLAGS = -g -Wl --dbgfile,x6scheme.dbg -Ln x6scheme.lbl

# The C stack: 1,792 bytes instead of cc65's 2 KB. Measured (v0.23.0, by
# filling it with a pattern, recursing until "Recursion too deep" in every
# shape at hand, and finding the lowest byte changed): peak use 1,321
# bytes, because the 6502's hardware stack fills first, after about 28
# levels. At 1,792 the depth limits are the same as at 2 KB; at 1,536 they
# drop by 1-3 levels. The rest of the 2 KB is main RAM for symbols. The
# size reaches the code through the linker symbol __STACKSIZE__.
C_STACK = 0x0700

x6scheme: $(OBJECTS)
	cl65 -t cx16 -Wl -D,__STACKSIZE__=$(C_STACK) $(if $(PROFILE),$(PROFILE_LDFLAGS)) -o $@ $(OBJECTS)

# Every object depends on every header (simple and safe for a project this
# size) and on .version, so a version change rebuilds the banner.
%.o: %.s
	cl65 -c -t cx16 -o $@ $<
%.o: %.c $(wildcard *.h) .version
	cl65 -c $(CFLAGS) $(if $(filter $<,$(HOT)),-Oi,-O) -o $@ $<

# Stamp file so a version change alone (new tag, dirty/clean) triggers a rebuild.
.version: FORCE
	@echo '$(VERSION)' | cmp -s - $@ || echo '$(VERSION)' > $@
FORCE:

version:
	@echo $(VERSION)

# Keep a copy of the executable named for its version, e.g. x6scheme-0.0.3.
snapshot: x6scheme
	cp x6scheme x6scheme-$(VERSION)

debug: clean
	$(MAKE) x6scheme DEBUG=1

# Generate the baked-in library source from the Scheme prelude.
prelude.c: prelude.scm prelude.h mkprelude.sh
	sh mkprelude.sh prelude.scm > $@

repl.c: builtins.h chomp.h debug.h environment.h eval.h lists.h read.h symbol.h types.h heap.h panic.h nonstdio.h prelude.h

.c.s:
	cl65 -S -I. $<

# Tests (see tests/run-host.sh and tests/emu/*.sh for details):
#   make test         host suites under ASan/UBSan
#   make test-stress  host suites with a GC before every allocation (slow)
#   make smoke        X16 build in the emulator, compared to smoke.expected
#   make measure      PRG size, free memory, fib timing, symbol capacity
#   make profile      where the X16 build spends its time on (f 12)
#   make check        test + smoke
# The emulator targets need x16emu on PATH (or X16EMU=/path/to/x16emu).
.PHONY: test test-stress smoke smoke-update measure profile check
test: prelude.c
	sh tests/run-host.sh
test-stress: prelude.c
	sh tests/run-host.sh -s
smoke: x6scheme
	sh tests/emu/smoke.sh
smoke-update: x6scheme
	sh tests/emu/smoke.sh -u
measure: x6scheme
	sh tests/emu/measure.sh
profile: x6scheme
	sh tests/emu/profile.sh
check: test smoke

clean:
	rm -f *.o x6scheme .version
	rm -rf tests/build tests/emu/out

# clean, but keep the generated prelude.c (use 'distclean' to remove it too)
distclean: clean
	rm -f prelude.c
