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
static int pending_down, pending_up;
static int retry_once, stall_write, cancel_on_sleep, timeout_budget;
static unsigned aborted;
static int irq_masked, pending_transfer;
static volatile int *pending_flag;
static unsigned restart_calls;
static int in_os, invalid_font, usb_active;
static unsigned os_calls, glyph_calls;
static unsigned char pixels[64][128];
int gint_world_switch(int (*f)(void))
{
    assert(!usb_active && !in_os);
    ++os_calls;
    in_os = 1;
    int result = f();
    in_os = 0;
    return result;
}
uint8_t const *e98_os_mini_glyph(short code, short *width)
{
    /* Synthetic API fixtures, not a distributed copy of the OS font. */
    static uint8_t const narrow[3] = {0xa5, 0x3c, 0x90};
    static uint8_t const wide[5] = {0x84, 0xc8, 0xa4, 0x84, 0x84};
    assert(in_os && !usb_active);
    ++glyph_calls;
    if (invalid_font && code == 'A') { *width = 9; return wide; }
    *width = (code == 'M' || code == 'W') ? 6 : (code == 'i' || code == 'l') ? 2 : 4;
    return *width > 4 ? wide : narrow;
}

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
void dclear(int color) { memset(pixels, color == C_BLACK, sizeof pixels); }
void drect(int x1, int y1, int x2, int y2, int color)
{
    (void)color;
    assert(x1 >= 0 && y1 >= 0 && x1 <= x2 && y1 <= y2 && x2 < 128 && y2 < 64);
}
void dpixel(int x, int y, int color) { drect(x, y, x, y, color); pixels[y][x] = (unsigned char)(color == C_BLACK); }
void dupdate(void) { ++frames; }
int keydown(int key) { assert(key == KEY_EXIT || key == KEY_F1); return key == KEY_EXIT && exit_down; }
/* Model gint: keydown changes only as queued events are consumed. */
void gint_setrestart(int enabled) { assert(enabled == 1); ++restart_calls; }
key_event_t pollevent(void)
{
    if (pending_down) {
        pending_down = 0;
        exit_down = 1;
        return (key_event_t){ KEY_EXIT, KEYEV_DOWN };
    }
    if (pending_up) {
        pending_up = 0;
        exit_down = 0;
        return (key_event_t){ KEY_EXIT, KEYEV_UP };
    }
    return (key_event_t){ 0, KEYEV_NONE };
}
key_event_t getkey(void)
{
    if (retry_once) {
        retry_once = 0;
        return (key_event_t){ KEY_F1, KEYEV_DOWN };
    }
    return (key_event_t){ KEY_EXIT, KEYEV_DOWN };
}
timeout_t timeout_make_ms(int ms) { return ms; }
int timeout_elapsed(timeout_t *t) { (void)t; if (timeout_budget > 0) { --timeout_budget; return 0; } return 1; }
void sleep_ms(int ms) { (void)ms; if (exit_down) pending_up = 1; }
void sleep(void) { if (cancel_on_sleep) pending_down = pending_up = 1; }
int intc_priority(int name, int level)
{
    assert(name == INTC_USB && level == 0);
    irq_masked = 1;
    return 0;
}
void usb_pipe_init_transfers(void)
{
    assert(irq_masked);
    pending_transfer = 0;
    pending_flag = NULL;
    ++aborted;
}
int usb_open(usb_interface_t const **i, int call)
{
    (void)i; (void)call; ++usb_opens; assert(!in_os); usb_active = !open_error; irq_masked = 0; return open_error;
}
int usb_is_open(void) { return 0; }
void usb_close(void) { assert(!pending_transfer); ++usb_closes; usb_active = 0; }
int usb_fxlink_fill_header(usb_fxlink_header_t *h, char const *a, char const *b, int n)
{
    (void)h; (void)a; (void)b; (void)n; return 1;
}
int usb_ff_bulk_output(void) { return 1; }
int usb_write_async(int pipe, void const *p, int n, bool dma, volatile int *flag)
{
    (void)pipe; (void)n;
    assert(p == wire_buffer && !dma && flag == &wire_done && !pending_transfer);
    ++writes;
    if (write_error) return write_error;
    if (stall_write) {
        pending_transfer = 1;
        pending_flag = flag;
    } else {
        *flag = 1;
    }
    return 0;
}
int usb_commit_async(int pipe, volatile int *flag)
{
    (void)pipe;
    assert(flag == &wire_done && !pending_transfer);
    *flag = 1;
    return 0;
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
    assert(device_main() == 1 && usb_opens == 0 && writes == 0 && os_calls == 0);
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
    /* Narrow and wide formats, variable advance, black and reverse text. */
    struct e98_mini_glyph g = {0};
    const uint8_t narrow[] = {0xa5, 0x3c, 0x90}, wide[] = {0x84, 0xc8, 0xa4, 0x84, 0x84};
    const uint8_t decoded[] = {0xa0, 0x50, 0x30, 0xc0, 0x90};
    assert(e98_mini_decode(&g, 4, narrow) && g.advance == 4);
    assert(memcmp(g.rows, decoded, 5) == 0);
    assert(e98_mini_decode(&g, 6, wide) && g.advance == 6);
    assert(memcmp(g.rows, wide, 5) == 0);
    assert(!e98_mini_decode(&g, 0, narrow) && !e98_mini_decode(&g, 9, wide));
    assert(!e98_mini_decode(&g, 4, NULL));
    load_mini();
    assert(mini_ready && os_calls == 1 && glyph_calls > 60);
    assert(text_width("iMi") == 10 && text_width("M") == 6);
    dclear(C_WHITE);
    ui_text(4, 3, C_BLACK, "M");
    assert(pixels[4][4] && pixels[4][9] && !pixels[4][5]);
    dclear(C_BLACK);
    ui_text(4, 3, C_WHITE, "M");
    assert(!pixels[4][4] && !pixels[4][9] && pixels[4][5]);
    invalid_font = 1;
    load_mini();
    assert(!mini_ready);
    finished(FAILED);
    invalid_font = 0;
    open_error = 1;
    assert(device_main() == 1 && usb_opens == 1 && usb_closes == 0);
    open_error = 0;
    assert(device_main() == 1 && usb_opens == 2 && usb_closes == 1);
    pending_down = 1;
    assert(!keydown(KEY_EXIT));
    assert(device_main() == 1 && usb_opens == 3 && usb_closes == 2);
    assert(!keydown(KEY_EXIT) && restart_calls == 4);
    retry_once = 1;
    assert(device_main() == 1 && usb_opens == 5 && usb_closes == 4);
    assert(restart_calls == 5);
    pending_down = pending_up = 1;
    assert(exit_requested() && !keydown(KEY_EXIT));
    assert(mini_ready);
    unsigned glyphs_before = glyph_calls, calls_before = os_calls;
    usb_active = 1;
    waiting();
    for (uint32_t i = 0; i <= E98_FLASH_SIZE; i += 64u * 1024u)
        sending(i);
    assert(glyph_calls == glyphs_before && os_calls == calls_before);
    usb_active = 0;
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
    pending_down = pending_up = 1;
    assert(send_chunk(&state, buffer, E98_CHUNK_SIZE) == -1 && writes == before);
    assert(state.cancelled);
    state.cancelled = 0;
    stall_write = 1;
    irq_masked = 0;
    unsigned abort_before = aborted;
    assert(send_chunk(&state, buffer, E98_CHUNK_SIZE) == -1);
    assert(aborted == abort_before + 1 && !pending_transfer && !pending_flag && irq_masked);
    irq_masked = 0;
    abort_before = aborted;
    timeout_budget = 5;
    cancel_on_sleep = 1;
    assert(send_chunk(&state, buffer, E98_CHUNK_SIZE) == -1);
    assert(state.cancelled && aborted == abort_before + 1 && !pending_transfer && irq_masked);
    cancel_on_sleep = timeout_budget = state.cancelled = 0;
    stall_write = 0;
    assert(send_chunk(&state, buffer, E98_CHUNK_SIZE) == 0);
    puts("ROM dumper native font, event cancellation, retry, asynchronous write and timeout cleanup passed");
    return 0;
}
