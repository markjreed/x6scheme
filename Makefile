x6scheme: tests/test-repl.c builtins.c chomp.c environment.c eval.c lists.c read.c symbol.c types.c
	cl65 -I. -t cx16 -o $@ $^
