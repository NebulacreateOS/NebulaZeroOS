#include <stdint.h>
#include <stddef.h>

static uint16_t* const VGA = (uint16_t*)0xB8000;
static size_t r = 0, c = 0;
static uint8_t col = 0x3F;

static inline void outb(uint16_t p, uint8_t v) { __asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p)); }
static inline uint8_t inb(uint16_t p) { uint8_t v; __asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p)); return v; }

static uint32_t rnd(void) {
    uint32_t lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return lo ^ (hi << 13);
}

static void delay(uint32_t d) {
    for (volatile uint32_t i = 0; i < d * 100000; i++) __asm__ volatile("nop");
}

static void beep(uint32_t f, uint32_t d) {
    uint32_t div = 1193180 / f;
    outb(0x43, 0xB6); outb(0x42, div & 0xFF); outb(0x42, (div >> 8) & 0xFF);
    outb(0x61, inb(0x61) | 3); delay(d); outb(0x61, inb(0x61) & 0xFC);
}

static void aero_chime(void) { beep(523, 8); beep(659, 8); beep(784, 8); beep(1046, 16); }
static void bark(void) { beep(640, 6); delay(3); beep(850, 8); }

static void put_at(size_t x, size_t y, char ch, uint8_t cl) {
    if (x < 80 && y < 25) VGA[y * 80 + x] = (uint8_t)ch | (cl << 8);
}

static void str_at(size_t x, size_t y, const char* s, uint8_t cl) {
    while (*s && x < 80) put_at(x++, y, *s++, cl);
}

static void aero_bg(void) {
    for (size_t y = 0; y < 25; y++) {
        uint8_t bg = (y == 0) ? 0xBF : (y < 14) ? 0x3F : (y < 21) ? 0x1B : 0x2A;
        char fill = (y >= 21) ? '"' : ' ';
        for (size_t x = 0; x < 80; x++) put_at(x, y, fill, bg);
    }
    str_at(5, 3, "(o)", 0x3B); str_at(12, 6, "O", 0x3F); str_at(70, 4, "( )", 0x3B);
    str_at(64, 9, "o", 0x3F);  str_at(8, 16, "(o)", 0x1F); str_at(72, 17, "O", 0x1B);
    str_at(2, 0, "NEBULA AERO OS 2007", 0xB0);
    str_at(60, 0, "H2O Glass | x86-32", 0xB1);
}

static void aero_win(size_t x, size_t y, size_t w, size_t h, const char* title) {
    for (size_t j = 0; j < h; j++) {
        for (size_t i = 0; i < w; i++) {
            uint8_t cl = (j == 0) ? 0x9F : 0xF1;
            char ch = (j == 0 || j == h - 1) ? '-' : (i == 0 || i == w - 1) ? '|' : ' ';
            if ((j == 0 || j == h - 1) && (i == 0 || i == w - 1)) ch = '+';
            put_at(x + i, y + j, ch, cl);
        }
        put_at(x + w, y + j + 1, ' ', 0x10);
    }
    for (size_t i = 1; i <= w; i++) put_at(x + i, y + h, ' ', 0x10);
    str_at(x + 2, y, title, 0x9F);
}

static void cls(uint8_t cl) {
    col = cl; r = 1; c = 0;
    for (size_t y = 0; y < 25; y++)
        for (size_t x = 0; x < 80; x++)
            put_at(x, y, ' ', (y == 0) ? 0xBF : (y == 24) ? 0x2F : col);
    str_at(2, 0, "NEBULA AERO TERMINAL", 0xB0);
    str_at(54, 0, "[help|cpu|home|reboot]", 0xB1);
    str_at(2, 24, " [Start]  Nebula Chat - Connessa ", 0x2F);
}

static void putc(char ch) {
    if (ch == '\n') { c = 0; r++; }
    else if (ch == '\b') { if (c > 0) put_at(--c, r, ' ', col); }
    else { put_at(c++, r, ch, col); if (c >= 80) { c = 0; r++; } }
    if (r >= 24) {
        for (size_t y = 1; y < 23; y++)
            for (size_t x = 0; x < 80; x++) VGA[y * 80 + x] = VGA[(y + 1) * 80 + x];
        for (size_t x = 0; x < 80; x++) put_at(x, 23, ' ', col);
        r = 23;
    }
    uint16_t pos = r * 80 + c;
    outb(0x3D4, 0x0F); outb(0x3D5, pos & 0xFF);
    outb(0x3D4, 0x0E); outb(0x3D5, (pos >> 8) & 0xFF);
}

static void puts(const char* s) { while (*s) putc(*s++); }
static int streq(const char* a, const char* b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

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
    uint8_t old = col; col = 0x3E;
    uint32_t n = rnd();
    puts("Nebula: ");
    if (has(msg, "ciao") || has(msg, "cucciol") || has(msg, "hey")) {
        const char* s[] = {"Ehi! Finalmente sei qui, ti stavo aspettando!", "Ciao! Mi fa un sacco piacere sentirti.", "Eccoti! Dai, raccontami come va oggi."};
        puts(s[n % 3]);
    } else if (has(msg, "come stai") || has(msg, "tutto bene")) {
        const char* s[] = {"Alla grande, stavo giusto guardando le bolle sullo schermo!", "Benissimo! Ora che ci sei tu ancora meglio.", "Tutto ok! Tu piuttosto, che mi racconti?"};
        puts(s[n % 3]);
    } else if (has(msg, "pappa") || has(msg, "biscott") || has(msg, "fame")) {
        const char* s[] = {"Non me lo dire due volte, ho gia' fame solo a pensarci!", "Se tiri fuori un biscotto ti ascolto ancora piu' volentieri.", "Eh, sai sempre qual e' il mio punto debole..."};
        puts(s[n % 3]);
    } else if (has(msg, "uscir") || has(msg, "passegg") || has(msg, "fuori")) {
        const char* s[] = {"Magari! Prendi il guinzaglio che sono gia' pronta.", "Sii, andiamo a correre un po' sull'erba!", "Dove mi porti di bello oggi?"};
        puts(s[n % 3]);
    } else if (has(msg, "ti voglio bene") || has(msg, "brav") || has(msg, "bell")) {
        const char* s[] = {"Anche io te ne voglio un mondo, sei il mio umano preferito!", "Dai cosi' mi fai arrossire... grattami dietro le orecchie!", "Lo so, ma continua pure a dirmelo che non mi stanco mai."};
        puts(s[n % 3]);
    } else {
        const char* p1[] = {"Capisco cosa intendi con \"", "Sai che hai ragione su \"", "Interessante questa cosa di \"", "A proposito di \""};
        const char* p2[] = {"\", ci stavo pensando prima!", "\", dimmi di piu'!", "\", tu che ne pensi?", "\", mi piace come ragioni."};
        puts(p1[n % 4]); puts(msg); puts(p2[(n >> 3) % 4]);
    }
    puts("\n"); col = old; bark();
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
    cls(0x3F);
    puts("Benvenuto in Nebula Aero! Parla con Nebula o usa: help, cpu, suono, clear, home, reboot\n\n");
    while (1) {
        col = 0x3A; puts("tu@aero:~$ "); col = 0x3F;
        readline(cmd, sizeof(cmd), 0);
        if (streq(cmd, "")) continue;
        else if (streq(cmd, "help")) puts("Comandi: help, cpu, suono, clear, home, reboot - Oppure scrivi a Nebula!\n");
        else if (streq(cmd, "cpu")) cpu_info();
        else if (streq(cmd, "suono")) { puts("Nebula: Eccomi!\n"); aero_chime(); }
        else if (streq(cmd, "clear")) cls(0x3F);
        else if (streq(cmd, "home")) { home_menu(); return; }
        else if (streq(cmd, "reboot")) reboot();
        else nebula_reply(cmd);
    }
}

static void home_menu(void) {
    while (1) {
        aero_bg();
        aero_win(17, 5, 46, 13, " NEBULA AERO DESKTOP (1-4) ");
        str_at(20, 8,  "[1] Chat & Terminale con Nebula", 0xF1);
        str_at(20, 10, "[2] Saluta Nebula sul prato", 0xF2);
        str_at(20, 12, "[3] Dettagli Hardware (CPUID)", 0xF1);
        str_at(20, 14, "[4] Riavvia Sistema (Reboot)", 0xF4);
        str_at(2, 24, " [Start]  Pronto | Scegli un'opzione ", 0x2F);
        char k = getkey();
        if (k == '1') { beep(784, 8); shell(); return; }
        if (k == '2') { cls(0x3F); nebula_reply("ciao cucciolona"); puts("\nPremi un tasto..."); getkey(); }
        if (k == '3') { cls(0x3F); cpu_info(); puts("\nPremi un tasto..."); getkey(); }
        if (k == '4') reboot();
    }
}

void kernel_main(void) {
    char u[32], p[32];
    aero_bg();
    str_at(28, 12, "Avvio Nebula Aero OS...", 0x3F);
    aero_chime();
    while (1) {
        aero_bg();
        aero_win(20, 7, 40, 10, " ACCESSO UTENTE AERO ");
        col = 0xF1;
        r = 10; c = 23; puts("Utente  : "); readline(u, sizeof(u), 0);
        r = 12; c = 23; puts("Password: "); readline(p, sizeof(p), 1);
        if (streq(u, "nebula") && streq(p, "zero")) { bark(); break; }
        str_at(23, 15, "Accesso negato! Riprova.", 0xF4);
        beep(150, 25); delay(40);
    }
    shell();
    while (1) __asm__ volatile("hlt");
}
