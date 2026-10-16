x6scheme: repl.c builtins.c argcheck.c chomp.c debug.c environment.c eval.c lists.c read.c symbol.c types.c heap.c panic.c nonstdio.c
	cl65 -I. $${DEBUG:+-DDEBUG=1} -O -t cx16 -o $@ $^

debug: clean
	$(MAKE) x6scheme DEBUG=1

repl.c: builtins.h chomp.h debug.h environment.h eval.h lists.h read.h symbol.h types.h heap.h panic.h nonstdio.h

.c.s:
	cl65 -S -I. $<

clean:
	rm -f *.o x6scheme
