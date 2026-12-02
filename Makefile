# Version: taken from git when available (the nearest tag, plus a commit count
# and hash if HEAD is past it, plus "-dirty" for uncommitted changes), e.g.
# "0.0.3" or "0.0.3-2-gabc1234-dirty". Without git (e.g. a source tarball) it
# falls back to the contents of version.txt. Keep version.txt equal to the
# latest release tag.
VERSION := $(shell git describe --tags --always --dirty 2>/dev/null | sed 's/^v//')
ifeq ($(VERSION),)
VERSION := $(shell cat version.txt)
endif

SOURCES = repl.c builtins.c argcheck.c chomp.c debug.c environment.c eval.c lists.c read.c symbol.c types.c heap.c panic.c nonstdio.c prelude.c prelude_run.c

x6scheme: $(SOURCES) .version
	cl65 -I. $${DEBUG:+-DDEBUG=1} '-DX6_VERSION="$(VERSION)"' -Oi -t cx16 -o $@ $(SOURCES)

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
prelude.c: prelude.l prelude.h mkprelude.sh
	sh mkprelude.sh prelude.l > $@

repl.c: builtins.h chomp.h debug.h environment.h eval.h lists.h read.h symbol.h types.h heap.h panic.h nonstdio.h prelude.h

.c.s:
	cl65 -S -I. $<

clean:
	rm -f *.o x6scheme .version

# clean, but keep the generated prelude.c (use 'distclean' to remove it too)
distclean: clean
	rm -f prelude.c
