/* Read-only flash acquisition companion, for fxSDK/gint on SH7305 GII only.
 * Install as an ordinary add-in; it never writes flash or the file system.
 * The initial installation itself changes storage, like any other add-in.
 */
#include <gint/display.h>
#include <gint/keyboard.h>
#include <gint/hardware.h>
#include <gint/usb.h>
#include <gint/usb-ff-bulk.h>
#include <stdint.h>
#include <stddef.h>
#include "capture_stream.h"

static uint8_t buffer[E98_CHUNK_SIZE];
static usb_interface_t const *interfaces[] = { &usb_ff_bulk, NULL };

static void show(char const *a, char const *b, char const *c)
{
    dclear(C_WHITE);
    dtext(1, 1, C_BLACK, a);
    dtext(1, 20, C_BLACK, b);
    dtext(1, 44, C_BLACK, c);
    dupdate();
}
static int send_bytes(int pipe, void const *bytes, int count)
{
    timeout_t deadline = timeout_make_ms(10000);
    return usb_write_sync_timeout(pipe, bytes, count, false, &deadline);
}
static int read_flash(void *context, uint32_t offset, uint8_t *bytes, size_t count)
{
    (void)context;
    if (keydown(KEY_EXIT))
        return -1;
    /* Uncached read-only mirror. Copy into RAM so USB never reads flash directly. */
    volatile uint8_t const *flash = (volatile uint8_t const *)0xa0000000u;
    for (size_t i = 0; i < count; ++i)
        bytes[i] = flash[offset + i];
    return 0;
}
static int send_chunk(void *context, void const *bytes, size_t count)
{
    int pipe = *(int *)context;
    return send_bytes(pipe, bytes, (int)count);
}
static int capture(void)
{
    usb_fxlink_header_t frame;
    if (!usb_fxlink_fill_header(&frame, "emu98", "rom", E98_CAPTURE_SIZE))
        return -1;
    int pipe = usb_ff_bulk_output();
    if (pipe < 0 || send_bytes(pipe, &frame, sizeof frame) ||
        e98_capture_stream(&pipe, read_flash, send_chunk, buffer))
        return -1;
    timeout_t deadline = timeout_make_ms(10000);
    return usb_commit_sync_timeout(pipe, &deadline);
}
int main(void)
{
    if (gint[HWMPU] != HWMPU_SH7305 || gint[HWCALC] != HWCALC_FX9860G_SH4 ||
        (gint[HWROM] & HW_LOADED) == 0 ||
        (gint[HWROM] & ~HW_LOADED) != E98_FLASH_SIZE) {
        show("Unsupported model", "SH4 GII / 4 MiB", "EXIT");
        getkey();
        return 1;
    }
    show("ROM backup", "Connect USB / fxlink", "EXE: start  EXIT: quit");
    if (getkey().key != KEY_EXE)
        return 0;
    if (usb_open(interfaces, GINT_CALL_NULL)) {
        show("USB open failed", "", "Press a key");
        getkey();
        return 1;
    }
    /* Explicit second key press instead of an indefinitely blocking open wait.
     * fxlink must have enumerated the interface before the user starts capture. */
    show("Wait for PC link", "EXE when connected", "EXIT: cancel");
    if (getkey().key != KEY_EXE || !usb_is_open()) {
        usb_close();
        return 1;
    }
    show("Sending 4 MiB...", "Keep cable connected", "Hold EXIT: cancel");
    int result = capture();
    usb_close();
    show(result ? "Stopped or failed" : "Capture sent", "Verify on computer", "Press a key");
    getkey();
    return result != 0;
}
