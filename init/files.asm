section .rodata
global etc_hostname, etc_motd, etc_path, etc_worlds, nsh_source, nsh_makefile, nsh_gen

etc_hostname: incbin "etc/hostname"
              db 0
etc_motd:     incbin "etc/motd"
              db 0
etc_path:     incbin "etc/path"
              db 0
etc_worlds:   incbin "etc/worlds"
              db 0
nsh_source:   incbin "src/nsh/src/main.c"
              db 0
nsh_makefile: incbin "src/nsh/Makefile"
              db 0
nsh_gen:      incbin "src/nsh/gen"
              db 0
