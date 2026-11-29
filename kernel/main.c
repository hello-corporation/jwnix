#include <common.h>

static void print_init_msg(void)
{
    terminal_set_fg_color(COLOR_MAGENTA);
    terminal_writestring("Successfully linked with C!\n");
    terminal_set_fg_color(COLOR_LIGHT_GREY);
}

#ifdef __i386__
const volatile u8 *videomode             = (const u8 *)0x0449;
const volatile u16 *video_base_io_port   = (const u16 *)0x0463;
const volatile u8 *hard_drives_detected  = (const u8 *)0x0475;
const volatile u16 *num_text_columns     = (const u16 *)0x044a;
const volatile u16 *keyboard_buffer_start = (const u16 *)0x0480;
const volatile u16 *keyboard_buffer_end   = (const u16 *)0x0482;

static void print_bios_data_area_info(void)
{
    //terminal_set_fg_color(COLOR_LIGHT_BLUE);
    //terminal_writestring("======================================\n");
    //terminal_set_fg_color(COLOR_WHITE);
    //terminal_writestring("Reading the BIOS data area\n");
    terminal_set_fg_color(COLOR_LIGHT_GREEN);

    terminal_writestring("Video mode is: ");
    terminal_print_byte(*videomode); /* 0x03 = 16 color 80*25 textmode */
    terminal_writestring("\n");

    terminal_writestring("Video base I/O port is: ");
    terminal_print_word(*video_base_io_port);
    terminal_writestring("\n");

    terminal_writestring("Number of hard drives detected: ");
    terminal_print_byte(*hard_drives_detected);
    terminal_writestring("\n");

    terminal_writestring("Number of columns (text mode): ");
    terminal_print_word(*num_text_columns);
    terminal_writestring("\n");

    terminal_writestring("Keyboard buffer start: ");
    terminal_print_word(*keyboard_buffer_start);
    terminal_writestring("\n");

    terminal_writestring("Keyboard buffer end:   ");
    terminal_print_word(*keyboard_buffer_end);
    terminal_writestring("\n");

    terminal_set_fg_color(COLOR_LIGHT_BLUE);
    terminal_writestring("======================================\n");
    terminal_set_fg_color(COLOR_LIGHT_GREY);
}
#endif


void start_kernel(void)
{
#ifdef __i386__
    cursor_init();
    print_init_msg();
    print_bios_data_area_info();
#else
    terminal_writestring("JasonWnix is booting...\n");
    terminal_set_fg_color(COLOR_GREEN);
    terminal_writestring("JasonWnix made it to long mode.\n");
    print_init_msg();
#endif
}

