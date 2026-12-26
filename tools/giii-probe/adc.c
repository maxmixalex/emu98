/* SH7305 only. No register writes or storage calls. */
#include <stdint.h>
extern void clear(void), show(void);
extern void print(int, int, const unsigned char*, int);
extern int get_key(unsigned int*);
static void raw(int x, int y, uint32_t v, int n) {
    unsigned char buf[9];
    buf[n] = 0;
    while (n) {
        buf[--n] = "0123456789ABCDEF"[v & 15];
        v >>= 4;
    }
    print(x, y * 8, buf, 0);
}
static void label(int row, const char* s) {
    print(0, row * 8, (const unsigned char*)s, 0);
}
#define D(a) (*(volatile const uint32_t*)(a))
#define W(a) (*(volatile const uint16_t*)(a))
struct sample {
    uint32_t gate;
    uint16_t ch2, csr, cr, tr;
};
static void capture(struct sample* s) {
    s->gate = D(0xa4150038);
    if (s->gate & 0x08000000u)
        return;
    s->ch2 = W(0xa4610084);
    s->csr = W(0xa4610088);
    s->cr = W(0xa461008a);
    s->tr = W(0xa461008c);
}
static void delay(unsigned n) {
    while (n--)
        __asm__ volatile("nop" ::: "memory");
}
int e98_probe(void) {
    struct sample history[5];
    unsigned rows = 1, key;
    capture(history);
    for (;;) {
        clear();
        label(0, "E98ADC SH4   EXE/EXIT");
        label(1, "  CH2  CSR  CR   TR");
        for (unsigned i = 0; i < rows; ++i) {
            const struct sample* s = history + i;
            const int y = i + 2;
            if (s->gate & 0x08000000u) {
                label(y, "  GATED");
                raw(54, y, s->gate, 8);
            } else {
                raw(12, y, s->ch2, 4);
                raw(42, y, s->csr, 4);
                raw(72, y, s->cr, 4);
                raw(102, y, s->tr, 4);
            }
            raw(0, y, i, 1);
        }
        label(7, rows == 1 ? "0:START   PRESS EXE" : "1:KEY  2-4:DELAY");
        show();
        key = 0;
        while (key != 30004u && key != 30002u)
            get_key(&key);
        if (key == 30002u)
            return 1;
        capture(history + 1);
        delay(32768);
        capture(history + 2);
        delay(1048576);
        capture(history + 3);
        delay(4194304);
        capture(history + 4);
        rows = 5;
    }
}
