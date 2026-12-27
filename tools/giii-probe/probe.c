/* Original, freestanding GIII test Add-in. Use the native CASIOWIN ABI,
 * never a host-injected syscall or physical flash write. */
#include <stdint.h>
#include <stddef.h>

extern void clear(void), show(void);
extern void print(int, int, const unsigned char*, int);
extern int get_key(unsigned int*);
extern int create(const uint16_t*, int, int*);
extern int open_file(const uint16_t*, int);
extern int close_file(int);
extern int write_file(int, const void*, int);
extern int read_file(int, void*, int, int);
extern int file_size(int);

void* memcpy(void* dst, const void* src, size_t n) {
    volatile unsigned char* d = dst;
    const unsigned char* s = src;
    for (size_t i = 0; i < n; ++i)
        d[i] = s[i];
    return dst;
}
static void line(unsigned y, const char* s) {
    print(0, (int)y * 8, (const unsigned char*)s, 0);
}
static void hexline(unsigned y, const char* name, int value) {
    char text[22];
    unsigned i = 0;
    while (name[i]) {
        text[i] = name[i];
        ++i;
    }
    text[i++] = ' ';
    text[i++] = '0';
    text[i++] = 'x';
    for (int shift = 28; shift >= 0; shift -= 4) {
        unsigned digit = ((uint32_t)value >> shift) & 15u;
        text[i++] = (char)(digit < 10 ? '0' + digit : 'A' + digit - 10);
    }
    text[i] = 0;
    line(y, text);
}
static unsigned key(void) {
    unsigned int k = 0;
    while (k != 30004u && k != 30002u)
        get_key(&k);
    return k;
}
static int file_test(void) {
    /* Unique disposable fixture; refuse rather than truncate an existing file.
     * GIII Fugue grows an initially empty file. All data lives in guest RAM. */
    uint16_t path[] = {'\\', '\\', 'f', 'l', 's', '0', '\\', 'E', '9',
                       '8',  'N',  'A', 'T', '.', 'b', 'i',  'n', 0};
    unsigned char payload[8];
    memcpy(payload, "E98-GIII", sizeof payload);
    unsigned char readback[8] = {0};
    int length = 0;
    int rc = create(path, 1, &length);
    if (rc < 0) {
        hexline(2, "CREATE", rc);
        return 0;
    }
    int fd = open_file(path, 3);
    if (fd < 0) {
        hexline(2, "OPEN", fd);
        return 0;
    }
    int written = write_file(fd, payload, 8);
    int size = file_size(fd);
    int read = read_file(fd, readback, 8, 0);
    int closed = close_file(fd);
    hexline(2, "WRITE", written);
    hexline(3, "SIZE", size);
    hexline(4, "READ", read);
    hexline(5, "CLOSE", closed);
    if (written != 8 || size != 8 || read != 8 || closed < 0)
        return 0;
    for (unsigned i = 0; i < 8; ++i)
        if (readback[i] != payload[i])
            return 0;
    return 1;
}
int e98_probe(void) {
    clear();
    line(0, "E98 GIII PROBE");
    line(2, "EXE: File test");
    line(4, "EXIT: Return");
    show();
    if (key() == 30002u)
        return 1;
    clear();
    line(0, "E98 GIII FILE");
    int ok = file_test();
    line(6, ok ? "PASS / EXIT" : "FAIL / EXIT");
    show();
    while (key() != 30002u) {
    }
    return 1;
}
