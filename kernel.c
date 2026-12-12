#include <stdint.h>
#include <stddef.h>

/* =========================================================================
 * HARDWARE I/O (Porte e Delay)
 * ========================================================================= */
static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static void delay(uint32_t count) {
    for (volatile uint32_t i = 0; i < count * 100000; i++) {
        __asm__ volatile ("nop");
    }
}

/* =========================================================================
 * PC SPEAKER (PIT canale 2 + Porta 0x61)
 * ========================================================================= */
static void play_sound(uint32_t freq) {
    if (freq == 0) return;
    uint32_t div = 1193180 / freq;
    outb(0x43, 0xB6);
    outb(0x42, (uint8_t)(div & 0xFF));
    outb(0x42, (uint8_t)((div >> 8) & 0xFF));

    uint8_t tmp = inb(0x61);
    if (tmp != (tmp | 3)) {
        outb(0x61, tmp | 3);
    }
}

static void nosound(void) {
    uint8_t tmp = inb(0x61) & 0xFC;
    outb(0x61, tmp);
}

static void beep(uint32_t freq, uint32_t duration) {
    play_sound(freq);
    delay(duration);
    nosound();
}

static void boot_jingle(void) {
    beep(440, 12);
    beep(554, 12);
    beep(659, 12);
    beep(880, 24);
}

/* =========================================================================
 * DRIVER VIDEO VGA (0xB8000 - 80x25 Text Mode)
 * ========================================================================= */
#define VGA_WIDTH  80
#define VGA_HEIGHT 25
#define VGA_MEMORY ((uint16_t*)0xB8000)

enum vga_color {
    VGA_BLACK = 0, VGA_BLUE = 1, VGA_GREEN = 2, VGA_CYAN = 3,
    VGA_RED = 4, VGA_MAGENTA = 5, VGA_BROWN = 6, VGA_LIGHT_GREY = 7,
    VGA_DARK_GREY = 8, VGA_LIGHT_BLUE = 9, VGA_LIGHT_GREEN = 10,
    VGA_LIGHT_CYAN = 11, VGA_LIGHT_RED = 12, VGA_LIGHT_MAGENTA = 13,
    VGA_YELLOW = 14, VGA_WHITE = 15
};

static size_t term_row = 0;
static size_t term_col = 0;
static uint8_t term_color = 0x0F;

static inline uint8_t vga_entry_color(enum vga_color fg, enum vga_color bg) {
    return fg | (bg << 4);
}

static inline uint16_t vga_entry(unsigned char uc, uint8_t color) {
    return (uint16_t)uc | ((uint16_t)color << 8);
}

static void update_cursor(size_t x, size_t y) {
    uint16_t pos = y * VGA_WIDTH + x;
    outb(0x3D4, 0x0F);
    outb(0x3D5, (uint8_t)(pos & 0xFF));
    outb(0x3D4, 0x0E);
    outb(0x3D5, (uint8_t)((pos >> 8) & 0xFF));
}

static void clear_screen(uint8_t color) {
    term_color = color;
    for (size_t y = 0; y < VGA_HEIGHT; y++) {
        for (size_t x = 0; x < VGA_WIDTH; x++) {
            VGA_MEMORY[y * VGA_WIDTH + x] = vga_entry(' ', color);
        }
    }
    term_row = 0;
    term_col = 0;
    update_cursor(0, 0);
}

static void scroll(void) {
    for (size_t y = 1; y < VGA_HEIGHT; y++) {
        for (size_t x = 0; x < VGA_WIDTH; x++) {
            VGA_MEMORY[(y - 1) * VGA_WIDTH + x] = VGA_MEMORY[y * VGA_WIDTH + x];
        }
    }
    for (size_t x = 0; x < VGA_WIDTH; x++) {
        VGA_MEMORY[(VGA_HEIGHT - 1) * VGA_WIDTH + x] = vga_entry(' ', term_color);
    }
    term_row = VGA_HEIGHT - 1;
}

static void putchar(char c) {
    if (c == '\n') {
        term_col = 0;
        if (++term_row == VGA_HEIGHT) scroll();
    } else if (c == '\b') {
        if (term_col > 0) {
            term_col--;
            VGA_MEMORY[term_row * VGA_WIDTH + term_col] = vga_entry(' ', term_color);
        }
    } else {
        VGA_MEMORY[term_row * VGA_WIDTH + term_col] = vga_entry(c, term_color);
        if (++term_col == VGA_WIDTH) {
            term_col = 0;
            if (++term_row == VGA_HEIGHT) scroll();
        }
    }
    update_cursor(term_col, term_row);
}

static void print(const char* str) {
    for (size_t i = 0; str[i] != '\0'; i++) {
        putchar(str[i]);
    }
}

static void print_at(const char* str, size_t x, size_t y, uint8_t color) {
    uint8_t old_color = term_color;
    term_color = color;
    term_col = x;
    term_row = y;
    print(str);
    term_color = old_color;
}

static void draw_box(size_t x, size_t y, size_t w, size_t h, uint8_t color) {
    for (size_t i = 0; i < w; i++) {
        VGA_MEMORY[y * VGA_WIDTH + (x + i)] = vga_entry('-', color);
        VGA_MEMORY[(y + h - 1) * VGA_WIDTH + (x + i)] = vga_entry('-', color);
    }
    for (size_t j = 0; j < h; j++) {
        VGA_MEMORY[(y + j) * VGA_WIDTH + x] = vga_entry('|', color);
        VGA_MEMORY[(y + j) * VGA_WIDTH + (x + w - 1)] = vga_entry('|', color);
    }
    VGA_MEMORY[y * VGA_WIDTH + x] = vga_entry('+', color);
    VGA_MEMORY[y * VGA_WIDTH + (x + w - 1)] = vga_entry('+', color);
    VGA_MEMORY[(y + h - 1) * VGA_WIDTH + x] = vga_entry('+', color);
    VGA_MEMORY[(y + h - 1) * VGA_WIDTH + (x + w - 1)] = vga_entry('+', color);
}

/* =========================================================================
 * FUNZIONI STRINGHE FREESTANDING
 * ========================================================================= */
static int strcmp(const char* s1, const char* s2) {
    while (*s1 && (*s1 == *s2)) {
        s1++;
        s2++;
    }
    return *(const unsigned char*)s1 - *(const unsigned char*)s2;
}

/* =========================================================================
 * DRIVER TASTIERA PS/2 (Polling Scancode Set 1)
 * ========================================================================= */
static const char scancode_ascii[128] = {
    0,  27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
    '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n',
    0, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`',
    0, '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0,
    '*', 0, ' ', 0
};

static char get_key(void) {
    while (1) {
        if (inb(0x64) & 1) {
            uint8_t sc = inb(0x60);
            if (!(sc & 0x80) && sc < 128) {
                char c = scancode_ascii[sc];
                if (c != 0) return c;
            }
        }
    }
}

static void read_line(char* buf, size_t max_len, int mask_password) {
    size_t idx = 0;
    while (1) {
        char c = get_key();
        if (c == '\n') {
            buf[idx] = '\0';
            putchar('\n');
            break;
        } else if (c == '\b') {
            if (idx > 0) {
                idx--;
                putchar('\b');
            }
        } else if (idx < max_len - 1) {
            buf[idx++] = c;
            putchar(mask_password ? '*' : c);
        }
    }
}

/* =========================================================================
 * CPUID & REBOOT HARDWARE
 * ========================================================================= */
static void cmd_cpu(void) {
    uint32_t eax, ebx, ecx, edx;
    char vendor[13];

    __asm__ volatile ("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(0));
    *(uint32_t*)(vendor + 0) = ebx;
    *(uint32_t*)(vendor + 4) = edx;
    *(uint32_t*)(vendor + 8) = ecx;
    vendor[12] = '\0';

    print("CPU Vendor : ");
    print(vendor);
    print("\n");

    char brand[49];
    __asm__ volatile ("cpuid" : "=a"(eax) : "a"(0x80000000));
    if (eax >= 0x80000004) {
        uint32_t* b_ptr = (uint32_t*)brand;
        for (uint32_t i = 0; i < 3; i++) {
            __asm__ volatile ("cpuid"
                : "=a"(b_ptr[i*4+0]), "=b"(b_ptr[i*4+1]), "=c"(b_ptr[i*4+2]), "=d"(b_ptr[i*4+3])
                : "a"(0x80000002 + i));
        }
        brand[48] = '\0';
        print("CPU Model  : ");
        print(brand);
        print("\n");
    } else {
        print("CPU Model  : Generic x86 32-bit Processor\n");
    }
}

static void sys_reboot(void) {
    print("Riavvio del sistema in corso...\n");
    beep(300, 15);
    uint8_t good = 0x02;
    while (good & 0x02) {
        good = inb(0x64);
    }
    outb(0x64, 0xFE);
    while (1) { __asm__ volatile ("hlt"); }
}

/* =========================================================================
 * SCHERMATE DEL SISTEMA (Login, Tour, Home Desktop, Terminale)
 * ========================================================================= */
static void show_login(void) {
    char user[32];
    char pass[32];
    uint8_t bg = vga_entry_color(VGA_WHITE, VGA_BLUE);
    uint8_t box_col = vga_entry_color(VGA_LIGHT_CYAN, VGA_BLUE);
    uint8_t err_col = vga_entry_color(VGA_YELLOW, VGA_RED);

    while (1) {
        clear_screen(bg);
        draw_box(20, 6, 40, 12, box_col);
        print_at(" NEBULA OS - AUTENTICAZIONE ", 26, 6, vga_entry_color(VGA_YELLOW, VGA_BLUE));

        print_at("Utente   : ", 24, 9, bg);
        read_line(user, sizeof(user), 0);

        print_at("Password : ", 24, 11, bg);
        read_line(pass, sizeof(pass), 1);

        if (strcmp(user, "nebula") == 0 && strcmp(pass, "zero") == 0) {
            beep(600, 10);
            beep(900, 15);
            break;
        } else {
            print_at(" Credenziali errate! Riprova. ", 25, 14, err_col);
            beep(150, 30);
            delay(50);
        }
    }
}

static void show_tour(void) {
    uint8_t bg = vga_entry_color(VGA_WHITE, VGA_BLACK);
    uint8_t title = vga_entry_color(VGA_LIGHT_CYAN, VGA_BLACK);
    uint8_t highlight = vga_entry_color(VGA_YELLOW, VGA_BLACK);

    clear_screen(bg);
    draw_box(5, 3, 70, 18, title);
    print_at(" BENVENUTO IN NEBULA OS (TOUR RAPIDO) ", 21, 3, highlight);

    print_at("1. Architettura : Kernel x86 32-bit freestanding in C puro.", 8, 6, bg);
    print_at("2. Video & Audio: Driver VGA 0xB8000 + PC Speaker su porta 0x61.", 8, 8, bg);
    print_at("3. Navigazione  : Usa il menu Home (tasti 1-5) o la shell.", 8, 10, bg);
    print_at("4. Comandi Shell: help, cpu, nebula, suono, clear, home, reboot.", 8, 12, bg);

    print_at("Premi un tasto qualsiasi per accedere al sistema...", 15, 17, highlight);
    get_key();
    beep(700, 8);
}

