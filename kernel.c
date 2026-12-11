#include <stdint.h>

// Memoria video VGA in modalità testo (80x25)
volatile uint16_t* const VGA_BUFFER = (uint16_t*)0xB8000;
const int VGA_WIDTH = 80;
const int VGA_HEIGHT = 25;

// Palette colori VGA
const uint8_t COLOR_GREEN  = 0x0A; // Verde chiaro su nero
const uint8_t COLOR_CYAN   = 0x0B; // Ciano chiaro su nero (per Nebula)
const uint8_t COLOR_WHITE  = 0x0F; // Bianco brillante su nero
const uint8_t COLOR_PURPLE = 0x0D; // Magenta/Viola (per Gentoo)

// Lettura di un byte da una porta I/O x86
static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

// Pulisce lo schermo con un colore di base
void clear_screen(uint8_t color) {
    uint16_t blank = ' ' | (color << 8);
    for (int i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++) {
        VGA_BUFFER[i] = blank;
    }
}

// Stampa una stringa a riga e colonna specifiche con il colore scelto
void print_string(const char* str, int row, int col, uint8_t color) {
    int index = row * VGA_WIDTH + col;
    for (int i = 0; str[i] != '\0'; i++) {
        VGA_BUFFER[index + i] = (uint8_t)str[i] | (color << 8);
    }
}

// Attende la pressione e il successivo rilascio del tasto INVIO (scancode 0x1C)
void wait_for_enter(void) {
    // 1. Aspetta la pressione (Make code: 0x1C)
    while (1) {
        if (inb(0x64) & 0x01) {          // Controlla se il buffer tastiera ha dati
            if (inb(0x60) == 0x1C) {     // Tasto INVIO premuto
                break;
            }
        }
    }
    // 2. Aspetta il rilascio (Break code: 0x9C) per non saltare la mappa successiva
    while (1) {
        if (inb(0x64) & 0x01) {
            if (inb(0x60) == 0x9C) {     // Tasto INVIO rilasciato
                break;
            }
        }
    }
}

// --- MAPPE DEL TOUR ---

void show_intro(void) {
    clear_screen(COLOR_GREEN);
    print_string("Benvenuto giocatore!", 6, 30, COLOR_GREEN);
    print_string("Bau! Sono Nebula, la tua guida.", 9, 24, COLOR_CYAN);
    print_string("Ti accompagnero' in un tour tra 3 terre leggendarie.", 11, 14, COLOR_WHITE);
    print_string("[ Premi INVIO per iniziare il viaggio ]", 16, 20, COLOR_GREEN);
}

void show_map_ubuntu(void) {
    clear_screen(COLOR_WHITE);
    print_string("=== MAPPA 1 / 3: TERRE DI UBUNTU ===", 4, 22, COLOR_CYAN);
    print_string("   /\\     /\\     Un mondo accogliente e pronto all'uso.", 8, 12, COLOR_WHITE);
    print_string("  /  \\___/  \\    Gestore pacchetti: APT (apt install)", 9, 12, COLOR_WHITE);
    print_string(" |   (o.o)   |   Filosofia: Umanita' verso gli altri.", 10, 12, COLOR_GREEN);
    print_string("  \\   ___   /    Nebula: \"Bau! Qui tutto funziona subito!\"", 11, 12, COLOR_CYAN);
    print_string("[ Premi INVIO per proseguire verso Arch ]", 17, 19, COLOR_GREEN);
}

void show_map_arch(void) {
    clear_screen(COLOR_WHITE);
    print_string("=== MAPPA 2 / 3: VETTE DI ARCH LINUX ===", 4, 20, COLOR_CYAN);
    print_string("       /\\        Un regno minimalista e rolling-release.", 8, 12, COLOR_WHITE);
    print_string("      /  \\       Gestore pacchetti: Pacman (pacman -Syu)", 9, 12, COLOR_WHITE);
    print_string("     / /\\ \\      Filosofia: KISS (Keep It Simple, Stupid).", 10, 12, COLOR_GREEN);
    print_string("    /_/  \\_\\     Nebula: \"Bau! Attento, qui si costruisce da zero!\"", 11, 12, COLOR_CYAN);
    print_string("[ Premi INVIO per raggiungere Gentoo ]", 17, 21, COLOR_GREEN);
}

void show_map_gentoo(void) {
    clear_screen(COLOR_WHITE);
    print_string("=== MAPPA 3 / 3: FORGIA DI GENTOO ===", 4, 21, COLOR_PURPLE);
    print_string("    .-----.      La terra della compilazione pura dal sorgente.", 8, 10, COLOR_WHITE);
    print_string("  .'  ___  '.    Gestore pacchetti: Portage (emerge)", 9, 10, COLOR_WHITE);
    print_string(" :   ( G )   :   Filosofia: Ottimizzazione estrema e scelta.", 10, 10, COLOR_GREEN);
    print_string("  '._______.'    Nebula: \"Bau! Senti il calore della CPU che compila!\"", 11, 10, COLOR_CYAN);
    print_string("[ Premi INVIO per aprire il terminale ]", 17, 20, COLOR_GREEN);
}

void show_terminal(void) {
    clear_screen(COLOR_GREEN);
    print_string("Tour completato! Nebula ti ha lasciato le chiavi del sistema.", 2, 2, COLOR_CYAN);
    print_string("nebula@zero:~$ _", 4, 2, COLOR_GREEN);
}

// --- ENTRY POINT DEL KERNEL ---

void kernel_main(void) {
    show_intro();
    wait_for_enter();

    show_map_ubuntu();
    wait_for_enter();

    show_map_arch();
    wait_for_enter();

    show_map_gentoo();
    wait_for_enter();

    show_terminal();

    // Arresto sicuro della CPU al termine
    while (1) {
        __asm__ volatile ("hlt");
    }
}
