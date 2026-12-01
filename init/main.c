#include <terminal.h>
#include <unix.h>

struct gate {
    u16 offset_low, selector;
    u8 ist, flags;
    u16 offset_middle;
    u32 offset_high, reserved;
};

static struct gate idt[256];
extern void int80(void), trap(void);

static struct gate gate(void (*handler)(void), u16 cs)
{
    u64 address = (u64)handler;
    return (struct gate){
        .offset_low = address, .selector = cs, .flags = 0x8e,
        .offset_middle = address >> 16, .offset_high = address >> 32
    };
}

static void interrupts_init(void)
{
    u16 cs;
    asm volatile("mov %%cs, %0" : "=r"(cs));
    for (unsigned i = 0; i < 256; i++)
        idt[i] = gate(trap, cs);
    idt[0x80] = gate(int80, cs);

    const struct {
        u16 limit;
        u64 base;
    } __attribute__((packed)) idtr = { sizeof idt - 1, (u64)idt };
    asm volatile("lidt %0" : : "m"(idtr) : "memory");
}

_Noreturn void kernel_trap(void)
{
    terminal_writestring("\ntrap\n");
    for (;;)
        asm volatile("hlt");
}

_Noreturn void start_kernel(void *programs, bool graphics)
{
    terminal_init(graphics);
    interrupts_init();
    unix_init(programs);
    char *motd[] = { "cat", "/etc/motd", 0 };
    cat(2, motd);
    char *argv[] = { "sh", 0 };
    for (;;) {
        sh_load_path();
        if (command_at("/bin", "sh"))
            exec_path("/bin/sh", 1, argv);
        else
            sh_main(1, argv);
    }
}
