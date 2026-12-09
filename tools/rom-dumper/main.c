/* Read-only flash acquisition companion, for fxSDK/gint on SH7305 GII only.
 * Installing the add-in changes storage, but the running companion does not.
 */
#ifdef E98_HOST_TEST
#include "test_gint.h"
#else
#include <gint/display.h>
#include <gint/gint.h>
#include <gint/cpu.h>
#include <gint/intc.h>
#include <gint/clock.h>
#include <gint/keyboard.h>
#include <gint/hardware.h>
#include <gint/usb.h>
#include <gint/usb-ff-bulk.h>
#endif
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "capture_stream.h"
#include "mini_font.h"

static uint8_t buffer[E98_CHUNK_SIZE];
/* Non-DMA USB writes may outlive a timeout or cancellation. Keep the source
   and callback flag valid until the SDK transfer state has been quiesced. */
static uint8_t wire_buffer[E98_CHUNK_SIZE];
static volatile int wire_done;
/* Internal gint API, tied to the pinned SDK build. With USB interrupts
   masked and no DMA, clearing these descriptors cannot race a callback. */
extern void usb_pipe_init_transfers(void);
static usb_interface_t const *interfaces[] = { &usb_ff_bulk, NULL };

enum {
    BAD_CPU = 1u, BAD_MODEL = 2u, BAD_ROM = 4u, BAD_FS = 8u
};

static unsigned hardware_errors(void)
{
    /* gint's hw_detect() stores HWROM and HWFS as bare values in some
       versions, despite the header's HW_LOADED convention. Accept both
       encodings, but never treat zero/unknown or another geometry as valid. */
    unsigned errors = 0;
    if (gint[HWMPU] != HWMPU_SH7305)
        errors |= BAD_CPU;
    if (gint[HWCALC] != HWCALC_FX9860G_SH4)
        errors |= BAD_MODEL;
    if ((gint[HWROM] & ~(uint32_t)HW_LOADED) != E98_FLASH_SIZE)
        errors |= BAD_ROM;
    if ((gint[HWFS] & ~(uint32_t)HW_LOADED) != HWFS_CASIOWIN)
        errors |= BAD_FS;
    return errors;
}

/* Copy the native glyphs once while the OS owns the hardware. Never call
   OS services after opening USB: a world switch would interrupt gint USB. */
extern uint8_t const *e98_os_mini_glyph(short code, short *width);
static struct e98_mini_glyph mini[95];
static int mini_ready;

static int load_mini_in_os(void)
{
    /* The complete ASCII repertoire used by this English UI. The digits,
       letters and punctuation can also appear in dynamic status counters. */
    static char const alphabet[] = " !%/0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    for (char const *c = alphabet; *c; ++c) {
        short width = 0;
        uint8_t const *bitmap = e98_os_mini_glyph((short)*c, &width);
        struct e98_mini_glyph *glyph = &mini[(unsigned)*c - 32u];
        if (*c == ' ' && width >= 1 && width <= 8) {
            glyph->advance = (uint8_t)width;
            for (unsigned y = 0; y < 5; ++y)
                glyph->rows[y] = 0;
        } else if (!e98_mini_decode(glyph, width, bitmap)) {
            return 0;
        }
    }
    return 1;
}

static void load_mini(void)
{
    mini_ready = gint_world_switch(GINT_CALL(load_mini_in_os));
}

static struct e98_mini_glyph const *mini_char(unsigned c)
{
    if (c < 32 || c > 126 || !mini[c - 32].advance)
        return NULL;
    return &mini[c - 32];
}

/* Width and drawing use the same proportional native advance. Keep the
   fallback only for unsupported hardware or an invalid font response. */
static int text_width(char const *s)
{
    int w = 0;
    if (!mini_ready) {
        dsize(s, NULL, &w, NULL);
        return w;
    }
    for (; *s; ++s) {
        struct e98_mini_glyph const *g = mini_char((unsigned char)*s);
        w += g ? g->advance : 4;
    }
    return w;
}

static void ui_text(int x, int y, int color, char const *s)
{
    if (!mini_ready) {
        dtext(x, y, color, s);
        return;
    }
    /* Native mini is five pixels high; center it in the existing 8px row. */
    for (; *s; ++s) {
        struct e98_mini_glyph const *g = mini_char((unsigned char)*s);
        if (!g) {
            x += 4;
            continue;
        }
        for (unsigned row = 0; row < 5; ++row)
            for (unsigned col = 0; col < g->advance; ++col)
                if ((g->rows[row] & (0x80u >> col)) && x + (int)col >= 0 &&
                    x + (int)col < 128 && y + 1 + (int)row >= 0 && y + 1 + (int)row < 64)
                    dpixel(x + (int)col, y + 1 + (int)row, color);
        x += g->advance;
    }
}

/* 128x64 monochrome UI with native proportional text, status icons and
   segmented progress. */
static void center(int y, int color, char const *s)
{
    ui_text((128 - text_width(s)) / 2, y, color, s);
}

static void right(int x, int y, char const *s)
{
    ui_text(x - text_width(s) + 1, y, C_BLACK, s);
}

static void footer(char const *s)
{
    drect(0, 54, 127, 63, C_BLACK);
    center(55, C_WHITE, s);
}

static void header(char const *title)
{
    dclear(C_WHITE);
    ui_text(4, 3, C_BLACK, title);
    right(123, 3, "emu98");
    drect(4, 13, 123, 13, C_BLACK);
}

static void box(int x, int y, int w, int h)
{
    drect(x, y, x + w - 1, y, C_BLACK);
    drect(x, y + h - 1, x + w - 1, y + h - 1, C_BLACK);
    drect(x, y + 1, x, y + h - 2, C_BLACK);
    drect(x + w - 1, y + 1, x + w - 1, y + h - 2, C_BLACK);
}

static void tick(int x, int y, int color)
{
    for (int i = 0; i < 3; ++i)
        dpixel(x + i, y + 2 + i, color);
    for (int i = 0; i < 5; ++i)
        dpixel(x + 2 + i, y + 4 - i, color);
}

static void cross(int x, int y)
{
    for (int i = 0; i < 7; ++i) {
        dpixel(x + i, y + i, C_BLACK);
        dpixel(x + 6 - i, y + i, C_BLACK);
    }
}

static void steps(unsigned active)
{
    static int const centers[] = {22, 64, 106};
    static char const *const labels[] = {"Link", "Send", "Done"};
    for (unsigned i = 0; i < 3; ++i) {
        int x = centers[i];
        if (i < 2) {
            if (i < active)
                drect(x + 5, 21, centers[i + 1] - 5, 21, C_BLACK);
            else
                for (int p = x + 6; p < centers[i + 1] - 4; p += 3)
                    dpixel(p, 21, C_BLACK);
        }
        box(x - 4, 17, 9, 9);
        if (i < active) {
            drect(x - 3, 18, x + 3, 24, C_BLACK);
            tick(x - 3, 19, C_WHITE);
        } else if (i == active) {
            drect(x - 1, 20, x + 1, 22, C_BLACK);
        }
        ui_text(x - text_width(labels[i]) / 2, 28, C_BLACK, labels[i]);
    }
}

static void waiting(void)
{
    header("ROM Backup");
    steps(0);
    center(41, C_BLACK, "Waiting for PC");
    footer("EXIT  Cancel");
    dupdate();
}

static void sending(uint32_t sent)
{
    char counter[24], percent[8];
    if (sent > E98_FLASH_SIZE)
        sent = E98_FLASH_SIZE;
    (void)snprintf(counter, sizeof counter, "%lu/4096 KiB",
                   (unsigned long)(sent / 1024u));
    (void)snprintf(percent, sizeof percent, "%lu%%",
                   (unsigned long)(sent * 100u / E98_FLASH_SIZE));
    header("ROM Backup");
    steps(1);
    ui_text(4, 38, C_BLACK, counter);
    right(123, 38, percent);
    unsigned filled = sent * 96u / E98_FLASH_SIZE;
    for (unsigned i = 0; i < 8; ++i) {
        int x = 4 + (int)i * 15;
        box(x, 46, 14, 7);
        for (unsigned j = 0; j < 12 && i * 12 + j < filled; ++j)
            drect(x + 1 + (int)j, 47, x + 1 + (int)j, 51, C_BLACK);
    }
    footer("Hold EXIT to cancel");
    dupdate();
}

static void warning(int x, int y)
{
    for (int row = 0; row < 13; ++row) {
        int half = row * 7 / 12;
        drect(x + 7 - half, y + row, x + 7 + half, y + row, C_BLACK);
    }
    drect(x + 7, y + 4, x + 7, y + 8, C_WHITE);
    dpixel(x + 7, y + 10, C_WHITE);
}

static void hardware_row(int y, char const *label, uint32_t raw, int bad)
{
    char value[9];
    (void)snprintf(value, sizeof value, "%08lX", (unsigned long)raw);
    ui_text(4, y, C_BLACK, label);
    right(110, y, value);
    if (bad)
        cross(117, y);
    else
        tick(117, y, C_BLACK);
}

static void unsupported(unsigned errors)
{
    dclear(C_WHITE);
    warning(4, 1);
    ui_text(23, 4, C_BLACK, "Unsupported model");
    drect(4, 15, 123, 15, C_BLACK);
    hardware_row(17, "CPU", gint[HWMPU], errors & BAD_CPU);
    hardware_row(26, "Model", gint[HWCALC], errors & BAD_MODEL);
    hardware_row(35, "ROM", gint[HWROM], errors & BAD_ROM);
    hardware_row(44, "FS", gint[HWFS], errors & BAD_FS);
    footer("EXIT  Close");
    dupdate();
}

enum outcome { SENT, CANCELLED, FAILED, USB_FAILED, TIMED_OUT };

static void finished(enum outcome result)
{
    dclear(C_WHITE);
    if (result == SENT) {
        box(53, 4, 22, 20);
        for (int i = 0; i < 5; ++i)
            drect(58 + i, 13 + i, 59 + i, 14 + i, C_BLACK);
        for (int i = 0; i < 10; ++i)
            drect(62 + i, 17 - i, 63 + i, 18 - i, C_BLACK);
        center(28, C_BLACK, "ROM sent");
        center(41, C_BLACK, "Verify on computer");
    } else {
        warning(57, 6);
        center(28, C_BLACK, result == CANCELLED ? "Cancelled" :
               result == USB_FAILED ? "USB open failed" :
               result == TIMED_OUT ? "Connection timeout" : "Transfer failed");
        center(41, C_BLACK, result == CANCELLED ? "No ROM saved here" :
               "Retry from Emu98");
    }
    footer("F1 Retry  EXIT Close");
    dupdate();
}

/* gint keydown() reflects consumed events, not just the physical scan.
   Drain the queue and latch a quick press even if release is already queued. */
static int exit_requested(void)
{
    int pressed = 0;
    key_event_t event;
    do {
        event = pollevent();
        if (event.key == KEY_EXIT && event.type == KEYEV_DOWN)
            pressed = 1;
    } while (event.type != KEYEV_NONE);
    return pressed || keydown(KEY_EXIT);
}

static void release_key(int key)
{
    while (keydown(key)) {
        sleep_ms(20);
        (void)exit_requested();
    }
}

static int wait_action(int allow_retry)
{
    /* A held cancel key must not also acknowledge the result screen. */
    (void)exit_requested();
    release_key(KEY_EXIT);
    for (;;) {
        key_event_t event = getkey();
        if (event.key == KEY_EXIT || (allow_retry && event.key == KEY_F1)) {
            release_key(event.key);
            return event.key == KEY_F1;
        }
    }
}

struct transfer {
    int pipe;
    uint32_t sent;
    int cancelled;
};

static int cancelled(struct transfer *state)
{
    if (exit_requested())
        state->cancelled = 1;
    return state->cancelled;
}

/* Abort only our own non-DMA operations, before usb_close() waits for
   outstanding writes. The SDK then powers off USB normally. */
static void abort_usb(void)
{
    intc_priority(INTC_USB, 0);
    usb_pipe_init_transfers();
}

static int await_wire(struct transfer *state)
{
    timeout_t deadline = timeout_make_ms(10000);
    while (!wire_done) {
        if (cancelled(state) || timeout_elapsed(&deadline)) {
            abort_usb();
            return -1;
        }
        sleep();
    }
    return 0;
}

static int send_bytes(struct transfer *state, void const *bytes, size_t count)
{
    if (!count || count > sizeof wire_buffer || cancelled(state))
        return -1;
    memcpy(wire_buffer, bytes, count);
    wire_done = 0;
    if (usb_write_async(state->pipe, wire_buffer, (int)count, false,
                        GINT_CALL_SET(&wire_done)))
        return -1;
    return await_wire(state);
}

static int read_flash(void *context, uint32_t offset, uint8_t *bytes, size_t count)
{
    struct transfer *state = context;
    if (cancelled(state) || offset > E98_FLASH_SIZE || count > E98_FLASH_SIZE - offset)
        return -1;
    /* Uncached read-only mirror. Copy into RAM so USB never reads flash directly. */
    volatile uint8_t const *flash = (volatile uint8_t const *)0xa0000000u;
    for (size_t i = 0; i < count; ++i)
        bytes[i] = flash[offset + i];
    return 0;
}

static int send_chunk(void *context, void const *bytes, size_t count)
{
    struct transfer *state = context;
    if (send_bytes(state, bytes, count))
        return -1;
    /* The other stream writes are the 16-byte header and 4-byte trailer.
       Redraw only after a successful data write and at 64 KiB intervals. */
    if (count == E98_CHUNK_SIZE) {
        state->sent += E98_CHUNK_SIZE;
        if ((state->sent % (64u * 1024u)) == 0 || state->sent == E98_FLASH_SIZE)
            sending(state->sent);
    }
    return 0;
}

static enum outcome capture(void)
{
    usb_fxlink_header_t frame;
    if (!usb_fxlink_fill_header(&frame, "emu98", "rom", E98_CAPTURE_SIZE))
        return FAILED;
    struct transfer state = { .pipe = usb_ff_bulk_output(), .sent = 0, .cancelled = 0 };
    if (state.pipe < 0 || cancelled(&state) ||
        send_bytes(&state, &frame, sizeof frame) ||
        e98_capture_stream(&state, read_flash, send_chunk, buffer) || cancelled(&state))
        return cancelled(&state) ? CANCELLED : FAILED;
    wire_done = 0;
    int result = usb_commit_async(state.pipe, GINT_CALL_SET(&wire_done));
    if (!result)
        result = await_wire(&state);
    return result ? (cancelled(&state) ? CANCELLED : FAILED) : SENT;
}

static enum outcome acquire(void)
{
    if (usb_open(interfaces, GINT_CALL_NULL))
        return USB_FAILED;
    waiting();
    timeout_t wait = timeout_make_ms(300000);
    int stop = exit_requested();
    while (!usb_is_open() && !stop && !timeout_elapsed(&wait)) {
        sleep_ms(20);
        stop = exit_requested();
    }
    enum outcome result;
    if (stop || exit_requested())
        result = CANCELLED;
    else if (!usb_is_open())
        result = TIMED_OUT;
    else {
        sending(0);
        result = capture();
    }
    if (result != SENT)
        abort_usb();
    usb_close();
    return result;
}

int main(void)
{
    /* Permit relaunching the same add-in from the original menu. */
    gint_setrestart(1);
    mini_ready = 0;
    unsigned errors = hardware_errors();
    if (errors) {
        unsupported(errors);
        (void)wait_action(0);
        return 1;
    }
    load_mini();
    for (;;) {
        enum outcome result = acquire();
        finished(result);
        if (!wait_action(1))
            return result != SENT;
    }
}
