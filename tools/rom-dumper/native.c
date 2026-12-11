/* Native CASIOWIN companion: the OS retains ownership of USB and display.
 * No gint USB dependency, NOR commands, updater calls or storage writes. */
#include "native_wire.h"

extern void e98_clear(void), e98_show(void);
extern void e98_print(int, int, const unsigned char *, int);
extern int e98_key(unsigned int *);
extern int e98_comm_open(unsigned short), e98_comm_close(int), e98_comm_selector(void);
extern int e98_comm_send(const uint8_t *, unsigned short), e98_comm_read(uint8_t *);

/* Freestanding compilers may lower aggregate initialization to these calls. */
void *memcpy(void *dst, const void *src, size_t n)
{
    volatile uint8_t *d = dst;
    const uint8_t *s = src;
    for (size_t i = 0; i < n; ++i)
        d[i] = s[i];
    return dst;
}
void *memset(void *dst, int value, size_t n)
{
    volatile uint8_t *d = dst;
    for (size_t i = 0; i < n; ++i)
        d[i] = (uint8_t)value;
    return dst;
}

#define KEY_EXE 30004u
#define KEY_EXIT 30002u
#define READ_TIMEOUT 6

static void line(unsigned row, const char *s)
{
    e98_print(0, (int)row * 8, (const unsigned char *)s, 0);
}
static unsigned action(void)
{
    unsigned key = 0;
    while (key != KEY_EXE && key != KEY_EXIT)
        e98_key(&key);
    return key;
}

/* Scope is the 4 MiB CASIOWIN 02.xx family. Check the dispatcher structure and
 * targets, not a firmware hash. The host independently checks flash capacity
 * via native DataTrans before installing the companion. */
static int supported(void)
{
    const volatile uint8_t *rom = (const volatile uint8_t *)0x80010000u;
    const char *magic = "CASIOWIN";
    for (unsigned i = 0; i < 8; ++i)
        if (rom[i] != (uint8_t)magic[i])
            return 0;
    if (rom[0x20] != '0' || rom[0x21] != '2')
        return 0;
    const volatile uint16_t *entry = (const volatile uint16_t *)0x80010070u;
    if ((entry[0] & 0xff00u) != 0xd200u || entry[1] != 0x4008u ||
        entry[2] != 0x002eu || entry[3] != 0x402bu || entry[4] != 9u)
        return 0;
    uintptr_t literal = 0x80010074u + 4u * (entry[0] & 255u);
    uint32_t table = *(const volatile uint32_t *)literal;
    static const unsigned ids[] = {0x28, 0x143, 0x150, 0x28d, 0x28e, 0x290, 0x293, 0x299, 0x90f};
    if ((table & 3u) || table < 0x80010000u || table > 0x80250000u - 4u * (0x90fu + 1u))
        return 0;
    for (unsigned i = 0; i < sizeof ids / sizeof *ids; ++i) {
        uint32_t target = *(const volatile uint32_t *)(uintptr_t)(table + 4u * ids[i]);
        if ((target & 1u) || target < 0x80010000u || target >= 0x80250000u)
            return 0;
        uint16_t opcode = *(const volatile uint16_t *)(uintptr_t)target;
        if (opcode == 0 || opcode == 0xffffu)
            return 0;
    }
    return 1;
}

static int read_expected(uint8_t expected, unsigned seconds)
{
    while (seconds--) {
        uint8_t b = 0;
        int rc = e98_comm_read(&b);
        if (!rc)
            return b == expected ? 0 : -1;
        if (rc != READ_TIMEOUT)
            return -1;
    }
    return -1;
}

struct transfer { uint32_t sent; };

static void number(char *p, unsigned value)
{
    static const unsigned places[] = {1000, 100, 10, 1};
    for (unsigned i = 0; i < 4; ++i) {
        char digit = '0';
        while (value >= places[i]) {
            value -= places[i];
            ++digit;
        }
        p[i] = digit;
    }
}
static void progress(uint32_t sent)
{
    char counter[] = "0000/4096 KiB";
    number(counter, sent >> 10);
    e98_clear();
    line(0, "ROM Backup     emu98");
    line(2, counter);
    line(4, "Sending to PC...");
    line(6, "Cancel on computer");
    e98_show();
}
static int read_flash(void *context, uint32_t offset, uint8_t *bytes, size_t count)
{
    (void)context;
    if (offset > E98_FLASH_SIZE || count > E98_FLASH_SIZE - offset)
        return -1;
    const volatile uint8_t *p = (const volatile uint8_t *)(uintptr_t)(0xa0000000u + offset);
    for (size_t i = 0; i < count; ++i)
        bytes[i] = p[i];
    return 0;
}
static int write_chunk(void *context, const void *bytes, size_t count)
{
    struct transfer *state = context;
    if (count > E98_CHUNK_SIZE || e98_comm_send(bytes, (unsigned short)count) ||
        read_expected(E98_NATIVE_ACK, 15))
        return -1;
    if (count == E98_CHUNK_SIZE) {
        state->sent += E98_CHUNK_SIZE;
        if (!(state->sent & 0xffffu))
            progress(state->sent);
    }
    return 0;
}
static int capture(void)
{
    struct transfer state = {0};
    uint8_t buffer[E98_CHUNK_SIZE] __attribute__((aligned(4)));
    uint8_t header[E98_NATIVE_HEADER_SIZE] __attribute__((aligned(4)));
    /* Wait for a benign P7 check; never accept addresses/lengths from the host. */
    for (unsigned i = 0; i < E98_NATIVE_PROBE_SIZE; ++i)
        if (read_expected(e98_native_probe[i], i == 0 ? 300u : 5u))
            return -1;
    e98_native_header(header);
    progress(0);
    if (write_chunk(&state, header, sizeof header))
        return -1;
    return e98_capture_stream(&state, read_flash, write_chunk, buffer);
}
int e98_native_main(void)
{
    if (!supported())
        return 1; /* Never call an unrecognized dispatcher. */
    for (;;) {
        e98_clear();
        line(0, "ROM Backup     emu98");
        line(2, "Connect USB cable");
        line(3, "Cancel OS USB popup");
        line(5, "EXE: Start");
        line(6, "EXIT: Close");
        e98_show();
        if (action() == KEY_EXIT)
            return 1;
        e98_clear();
        line(0, "ROM Backup     emu98");
        line(3, "Waiting for PC...");
        e98_show();
        int opened = e98_comm_open(0x20u);
        int selected = e98_comm_selector() == 1;
        int result = -1;
        if ((opened == 0 || opened == 1) && selected)
            result = capture();
        if (selected)
            e98_comm_close(1);
        e98_clear();
        line(0, "ROM Backup     emu98");
        line(2, result ? "Transfer failed" : "ROM sent");
        line(4, result ? "Retry from Emu98" : "Verify on computer");
        line(6, "EXE Retry EXIT Close");
        e98_show();
        if (action() == KEY_EXIT)
            return result != 0;
    }
}
