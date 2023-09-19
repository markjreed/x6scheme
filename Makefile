x6scheme: repl.c builtins.c chomp.c environment.c eval.c lists.c read.c symbol.c types.c heap.c panic.c nonstdio.c
	cl65 -I. -t cx16 -o $@ $^

repl.c: builtins.h chomp.h environment.h eval.h lists.h read.h symbol.h types.h heap.h panic.h nonstdio.h

.c.s:
	cl65 -S -I. $<
