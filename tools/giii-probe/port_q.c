/* Read-only GIII board observation. Never switch the pin mux to get a reading. */
#include <stdint.h>

extern void clear(void), show(void);
extern void print(int, int, const unsigned char*, int);
extern int get_key(unsigned int*);

static void line(int row, const char* s) {
    print(0, row * 8, (const unsigned char*)s, 0);
}

static void hex(char* p, unsigned value, unsigned digits) {
    while (digits) {
        p[--digits] = "0123456789ABCDEF"[value & 15];
        value >>= 4;
    }
}

int e98_probe(void) {
    const volatile uint16_t* const pqcr = (const volatile uint16_t*)0xa405011a;
    const volatile uint8_t* const pqdr = (const volatile uint8_t*)0xa405013a;
    unsigned key;
    do {
        const unsigned before = *pqcr;
        const unsigned data = *pqdr;
        const unsigned after = *pqcr;
        char raw[5], bits[4];
        for (unsigned i = 0; i < 3; ++i) {
            const unsigned mask = 3u << (2 * i);
            const int input = (before & (2u << (2 * i))) && !((before ^ after) & mask);
            bits[2 - i] = input ? (char)('0' + ((data >> i) & 1)) : '?';
        }
        bits[3] = 0;
        clear();
        line(0, "E98Q  GIII GPIO");
        line(1, "PQCR");
        hex(raw, before, 4);
        raw[4] = 0;
        print(36, 8, (const unsigned char*)raw, 0);
        line(2, "PQDR");
        hex(raw, data, 2);
        raw[2] = 0;
        print(36, 16, (const unsigned char*)raw, 0);
        line(4, "Q2 Q1 Q0");
        print(60, 32, (const unsigned char*)bits, 0);
        line(6, "EXE Read   EXIT End");
        show();
        key = 0;
        while (key != 30004u && key != 30002u)
            get_key(&key);
    } while (key == 30004u);
    return 1;
}
