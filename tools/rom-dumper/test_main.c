/* Public host regression of the actual add-in's hardware gate and LCD layout.
   No physical memory is read and no USB device is opened. */
#include <assert.h>
#include <string.h>
#define E98_HOST_TEST
#define main device_main
#include "main.c"
#undef main

uint32_t gint[16];
usb_interface_t usb_ff_bulk;
static unsigned frames, usb_opens, usb_closes, writes;
static int open_error, exit_down, write_error;

void dsize(char const *s, void const *font, int *w, int *h)
{
    (void)font;
    /* Conservative fixed 6-pixel advance, 8-pixel tall monochrome font. */
    if (w) *w = (int)strlen(s) * 6;
    if (h) *h = 8;
}
void dtext(int x, int y, int color, char const *s)
{
    (void)color;
    int w, h;
    dsize(s, NULL, &w, &h);
    assert(x >= 0 && y >= 0 && x + w <= 128 && y + h <= 64);
}
void dclear(int color) { (void)color; }
void drect(int x1, int y1, int x2, int y2, int color)
{
    (void)color;
    assert(x1 >= 0 && y1 >= 0 && x1 <= x2 && y1 <= y2 && x2 < 128 && y2 < 64);
}
void dpixel(int x, int y, int color) { drect(x, y, x, y, color); }
void dupdate(void) { ++frames; }
int keydown(int key) { assert(key == KEY_EXIT); return exit_down; }
key_event_t getkey(void) { return (key_event_t){ KEY_EXIT }; }
timeout_t timeout_make_ms(int ms) { return ms; }
int timeout_elapsed(timeout_t *t) { (void)t; return 1; }
void sleep_ms(int ms) { (void)ms; }
int usb_open(usb_interface_t const **i, int call)
{
    (void)i; (void)call; ++usb_opens; return open_error;
}
int usb_is_open(void) { return 0; }
void usb_close(void) { ++usb_closes; }
int usb_fxlink_fill_header(usb_fxlink_header_t *h, char const *a, char const *b, int n)
{
    (void)h; (void)a; (void)b; (void)n; return 1;
}
int usb_ff_bulk_output(void) { return 1; }
int usb_write_sync_timeout(int pipe, void const *p, int n, bool b, timeout_t *t)
{
    (void)pipe; (void)p; (void)n; (void)b; (void)t; ++writes; return write_error;
}
int usb_commit_sync_timeout(int pipe, timeout_t *t)
{
    (void)pipe; (void)t; return 0;
}
static void supported(uint32_t rom_flag, uint32_t fs_flag)
{
    gint[HWMPU] = HWMPU_SH7305;
    gint[HWCALC] = HWCALC_FX9860G_SH4;
    gint[HWROM] = E98_FLASH_SIZE | rom_flag;
    gint[HWFS] = HWFS_CASIOWIN | fs_flag;
}
int main(void)
{
    supported(0, 0);
    assert(hardware_errors() == 0);
    supported(HW_LOADED, 0);
    assert(hardware_errors() == 0);
    supported(0, HW_LOADED);
    assert(hardware_errors() == 0);
    supported(HW_LOADED, HW_LOADED);
    assert(hardware_errors() == 0);
    gint[HWMPU] = 3;
    assert(hardware_errors() == BAD_CPU);
    assert(device_main() == 1 && usb_opens == 0 && writes == 0);
    supported(0, 0);
    gint[HWCALC] = 3;
    assert(hardware_errors() == BAD_MODEL);
    gint[HWROM] = 8u * 1024u * 1024u;
    gint[HWFS] = 2;
    assert(hardware_errors() == (BAD_MODEL | BAD_ROM | BAD_FS));
    unsupported(hardware_errors());
    supported(0, 0);
    gint[HWROM] = 0;
    assert(hardware_errors() == BAD_ROM);
    gint[HWROM] = HW_LOADED;
    assert(hardware_errors() == BAD_ROM);
    supported(0, 0);
    gint[HWFS] = 0;
    assert(hardware_errors() == BAD_FS);
    supported(0, 0);
    open_error = 1;
    assert(device_main() == 1 && usb_opens == 1 && usb_closes == 0);
    open_error = 0;
    assert(device_main() == 1 && usb_opens == 2 && usb_closes == 1);
    exit_down = 1;
    assert(device_main() == 1 && usb_opens == 3 && usb_closes == 2);
    exit_down = 0;
    waiting();
    for (uint32_t i = 0; i <= E98_FLASH_SIZE; i += 64u * 1024u)
        sending(i);
    for (int i = SENT; i <= TIMED_OUT; ++i)
        finished((enum outcome)i);
    struct transfer state = { .pipe = 1, .sent = 0, .cancelled = 0 };
    unsigned before = frames;
    assert(send_chunk(&state, buffer, 16) == 0 && state.sent == 0);
    for (unsigned i = 0; i < 128; ++i)
        assert(send_chunk(&state, buffer, E98_CHUNK_SIZE) == 0);
    assert(state.sent == 65536u && frames == before + 1);
    write_error = 1;
    assert(send_chunk(&state, buffer, E98_CHUNK_SIZE) == -1 && state.sent == 65536u);
    write_error = 0;
    before = writes;
    exit_down = 1;
    assert(send_chunk(&state, buffer, E98_CHUNK_SIZE) == -1 && writes == before);
    assert(state.cancelled);
    puts("ROM dumper hardware encodings, rejection, timeout, progress and LCD bounds passed");
    return 0;
}
