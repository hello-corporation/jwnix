.PHONY: dst src install

dst: src/main.c
	cc -o dst/bin/sh src/main.c

src: gen
	lord < gen > /tmp/nsh.c
	cc -o /tmp/nsh-check /tmp/nsh.c
	cat /tmp/nsh.c > src/main.c

install: dst
	cat dst/bin/sh > /bin/sh
