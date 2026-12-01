section .rodata
global etc_hostname, etc_motd

etc_hostname: incbin "etc/hostname"
              db 0
etc_motd:     incbin "etc/motd"
              db 0
