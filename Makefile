x6scheme: repl.c builtins.c argcheck.c chomp.c debug.c environment.c eval.c lists.c read.c symbol.c types.c heap.c panic.c nonstdio.c prelude.c prelude_run.c
	cl65 -I. $${DEBUG:+-DDEBUG=1} -Oi -t cx16 -o $@ $^

debug: clean
	$(MAKE) x6scheme DEBUG=1

# Generate the baked-in library source from the Scheme prelude.
prelude.c: prelude.l prelude.h mkprelude.sh
	sh mkprelude.sh prelude.l > $@

repl.c: builtins.h chomp.h debug.h environment.h eval.h lists.h read.h symbol.h types.h heap.h panic.h nonstdio.h prelude.h

.c.s:
	cl65 -S -I. $<

clean:
	rm -f *.o x6scheme

# clean, but keep the generated prelude.c (use 'distclean' to remove it too)
distclean: clean
	rm -f prelude.c
