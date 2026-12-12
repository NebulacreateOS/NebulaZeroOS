#include <stdint.h>
#include <stddef.h>

static uint16_t* const VGA = (uint16_t*)0xB8000;
static size_t r = 0, c = 0;
static uint8_t col = 0x0F;

static inline void outb(uint16_t p, uint8_t v) { __asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p)); }
static inline uint8_t inb(uint16_t p) { uint8_t v; __asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p)); return v; }

static void delay(uint32_t d) {
    for (volatile uint32_t i = 0; i < d * 100000; i++) __asm__ volatile("nop");
}

static void beep(uint32_t f, uint32_t d) {
    uint32_t div = 1193180 / f;
    outb(0x43, 0xB6); outb(0x42, div & 0xFF); outb(0x42, (div >> 8) & 0xFF);
    outb(0x61, inb(0x61) | 3);
    delay(d);
    outb(0x61, inb(0x61) & 0xFC);
}

static void bark(void) { beep(640, 7); delay(4); beep(850, 9); }

static void cls(uint8_t cl) {
    col = cl; r = 0; c = 0;
    for (size_t i = 0; i < 80 * 25; i++) VGA[i] = ' ' | (col << 8);
}

static void putc(char ch) {
    if (ch == '\n') { c = 0; r++; }
    else if (ch == '\b') { if (c > 0) VGA[r * 80 + (--c)] = ' ' | (col << 8); }
    else { VGA[r * 80 + (c++)] = (uint8_t)ch | (col << 8); if (c >= 80) { c = 0; r++; } }
    if (r >= 25) {
        for (size_t i = 0; i < 80 * 24; i++) VGA[i] = VGA[i + 80];
        for (size_t i = 80 * 24; i < 80 * 25; i++) VGA[i] = ' ' | (col << 8);
        r = 24;
    }
    uint16_t pos = r * 80 + c;
    outb(0x3D4, 0x0F); outb(0x3D5, pos & 0xFF);
    outb(0x3D4, 0x0E); outb(0x3D5, (pos >> 8) & 0xFF);
}

static void puts(const char* s) { while (*s) putc(*s++); }

static int streq(const char* a, const char* b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static int has(const char* s, const char* sub) {
    for (; *s; s++) {
        const char *a = s, *b = sub;
        while (*a && *b && *a == *b) { a++; b++; }
        if (!*b) return 1;
    }
    return 0;
}

static char getkey(void) {
    static const char map[] = {
        0,27,'1','2','3','4','5','6','7','8','9','0','-','=','\b','\t',
        'q','w','e','r','t','y','u','i','o','p','[',']','\n',0,
        'a','s','d','f','g','h','j','k','l',';','\'','`',0,'\\',
        'z','x','c','v','b','n','m',',','.','/',0,'*',0,' '
    };
    while (1) {
        if (inb(0x64) & 1) {
            uint8_t sc = inb(0x60);
            if (sc < sizeof(map) && map[sc]) return map[sc];
        }
    }
}

static void readline(char* buf, size_t max, int mask) {
    size_t i = 0;
    while (1) {
        char k = getkey();
        if (k == '\n') { buf[i] = 0; putc('\n'); return; }
        if (k == '\b') { if (i > 0) { i--; putc('\b'); } }
        else if (i < max - 1) { buf[i++] = k; putc(mask ? '*' : k); }
    }
}

static void cpu_info(void) {
    uint32_t eax, v[4] = {0};
    __asm__ volatile("cpuid":"=a"(eax),"=b"(v[0]),"=c"(v[2]),"=d"(v[1]):"a"(0));
    puts("Vendor: "); puts((char*)v); puts("\n");
    __asm__ volatile("cpuid":"=a"(eax):"a"(0x80000000));
    if (eax >= 0x80000004) {
        uint32_t b[13] = {0};
        for (uint32_t i = 0; i < 3; i++)
            __asm__ volatile("cpuid":"=a"(b[i*4]),"=b"(b[i*4+1]),"=c"(b[i*4+2]),"=d"(b[i*4+3]):"a"(0x80000002+i));
        puts("Model : "); puts((char*)b); puts("\n");
    }
}

static void nebula_reply(const char* msg) {
    static uint32_t turn = 0;
    uint8_t old = col;
    col = 0x0E;
    puts(" /^ ^\\  Nebula: ");
    if (has(msg, "ciao") || has(msg, "cucciol") || has(msg, "amore"))
        puts("\"Bau bau! Ciao umano preferito, mi sei mancato tantissimo!\"\n");
    else if (has(msg, "come stai") || has(msg, "tutto bene"))
        puts("\"Bau! Sto benissimo, ho tanta voglia di coccole e di correre!\"\n");
    else if (has(msg, "biscott") || has(msg, "pappa") || has(msg, "fame") || has(msg, "crocc"))
        puts("\"Bau! Ho sempre fame! Me lo dai un bel biscottino buono?\"\n");
    else if (has(msg, "palla") || has(msg, "gioc") || has(msg, "passegg") || has(msg, "uscir"))
        puts("\"Wof bau! Si, andiamo fuori a giocare, prendo subito la pallina!\"\n");
    else if (has(msg, "brav") || has(msg, "bell") || has(msg, "carezz"))
        puts("\"Bauu! Grazie, grattami ancora dietro le orecchie che mi piace!\"\n");
    else if (has(msg, "nanna") || has(msg, "dormir") || has(msg, "buonanotte"))
        puts("\"Uff... bau! Mi acciambello vicino a te per fare la nanna.\"\n");
    else {
        const char* ans[] = {
            "\"Bau bau! Ti ascolto sempre con le orecchie ben drizzate!\"\n",
            "\"Wof! Non ho capito tutto, ma sono felicissima di stare con te!\"\n",
            "\"Bau! Sei il miglior padrone del mondo, ti voglio un mondo di bene!\"\n",
            "\"Bau bau! Dai, dimmi qualcos'altro o fammi una bella carezza!\"\n"
        };
        puts(ans[(turn++) % 4]);
    }
    col = old;
    bark();
}

static void reboot(void) {
    beep(300, 15);
    while (inb(0x64) & 2);
    outb(0x64, 0xFE);
    while (1) __asm__ volatile("hlt");
}

static void home_menu(void);

static void shell(void) {
    char cmd[64];
    cls(0x07);
    puts("Parla con Nebula in italiano! (comandi: help, cpu, suono, clear, home, reboot)\n\n");
    while (1) {
        col = 0x0A; puts("tu@nebula:~$ "); col = 0x07;
        readline(cmd, sizeof(cmd), 0);
        if (streq(cmd, "")) continue;
        else if (streq(cmd, "help")) puts("Comandi: help, cpu, suono, clear, home, reboot - Oppure scrivi a Nebula!\n");
        else if (streq(cmd, "cpu")) cpu_info();
        else if (streq(cmd, "suono")) { puts("\"Bau bau!\"\n"); bark(); }
        else if (streq(cmd, "clear")) cls(0x07);
        else if (streq(cmd, "home")) { home_menu(); return; }
        else if (streq(cmd, "reboot")) reboot();
        else nebula_reply(cmd);
    }
}

static void home_menu(void) {
    while (1) {
        cls(0x1F);
        puts("================================================================================\n");
        puts("  NEBULA OS - HOME DESKTOP (Premi un tasto da 1 a 4)\n");
        puts("================================================================================\n\n");
        puts("  [1] Parla con Nebula (Terminale Interattivo)\n");
        puts("  [2] Fai una carezza a Nebula\n");
        puts("  [3] Informazioni Processore (CPUID)\n");
        puts("  [4] Riavvia Sistema (Reboot)\n");
        char k = getkey();
        if (k == '1') { beep(650, 8); shell(); return; }
        if (k == '2') { cls(0x0F); nebula_reply("brava cucciolona"); puts("\nPremi un tasto..."); getkey(); }
        if (k == '3') { cls(0x0A); cpu_info(); puts("\nPremi un tasto..."); getkey(); }
        if (k == '4') reboot();
    }
}

void kernel_main(void) {
    char u[32], p[32];
    cls(0x0F); puts("Avvio Nebula OS...\n"); bark();
    while (1) {
        cls(0x1F);
        puts("=== NEBULA OS LOGIN ===\n\nUtente  : "); readline(u, sizeof(u), 0);
        puts("Password: "); readline(p, sizeof(p), 1);
        if (streq(u, "nebula") && streq(p, "zero")) { bark(); break; }
        puts("\nPassword errata! Nebula: \"Grrr... riprova!\"\n"); beep(150, 25);
    }
    shell();
    while (1) __asm__ volatile("hlt");
}
