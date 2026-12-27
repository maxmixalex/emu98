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
// Only touch a private, full cache line within this invocation's stack.
// Never write through the uncached alias or modify cache controls.
static const char* alias_test(void) {
    volatile uint32_t scratch[24];
    uintptr_t a = ((uintptr_t)&scratch[0] + 31u) & ~(uintptr_t)31u;
    if (a < 0x88000000u || a > 0x8807ffe0u)
        return "other stack";
    volatile uint32_t* word = (volatile uint32_t*)a;
    volatile const uint32_t* alias = (volatile const uint32_t*)(a | 0x20000000u);
    *word = 0x11223344u;
    uint32_t v = *word;
    const uint32_t next = ~*alias;
    *word = next;
    for (unsigned i = 0; i < 32; ++i)
        __asm__ volatile("nop" ::: "memory");
    if (v != 0x11223344u || *word != next)
        return "unstable";
    return *alias == next ? "visible" : "private";
}
int e98_probe(void) {
    unsigned key;
    do {
        const uint32_t ccr = D(0xff00001c), clock = D(0xa4150000);
        const uint32_t w0 = D(0xfec10024), w3 = D(0xfec1002c);
        const uint32_t gate = D(0xa4150038);
        const int on = !(gate & 0x08000000u);
        const unsigned b = on ? W(0xa4610082) : 0, c = on ? W(0xa4610084) : 0,
                       status = on ? W(0xa4610088) : 0;
        const uint16_t control = W(0xa405011a);
        const uint8_t pins = *(volatile const uint8_t*)0xa405013a;
        clear();
        label(0, "E98BUS SH4   EXE/EXIT");
        label(1, "CCR");
        raw(42, 1, ccr, 8);
        label(2, "FRQ");
        raw(42, 2, clock, 8);
        label(3, "BSC");
        raw(24, 3, w0, 8);
        raw(76, 3, w3, 8);
        label(4, "MSTP2");
        raw(42, 4, gate, 8);
        if (on) {
            label(5, "ADC");
            raw(30, 5, b, 4);
            raw(60, 5, c, 4);
            raw(90, 5, status, 4);
        } else
            label(5, "ADC gated");
        label(6, "PQ");
        raw(30, 6, control, 4);
        raw(64, 6, pins, 2);
        label(7, "P2");
        print(24, 56, (const unsigned char*)alias_test(), 0);
        show();
        key = 0;
        while (key != 30004u && key != 30002u)
            get_key(&key);
    } while (key == 30004u);
    return 1;
}
