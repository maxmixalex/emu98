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

#define FLASH_SIZE (4u * 1024u * 1024u)
#define CHUNK_SIZE 4096u
static uint8_t buffer[CHUNK_SIZE];
static usb_interface_t const *interfaces[] = { &usb_ff_bulk, NULL };

static void show(char const *a, char const *b, char const *c)
{
    dclear(C_WHITE);
    dtext(1, 1, C_BLACK, a);
    dtext(1, 20, C_BLACK, b);
    dtext(1, 44, C_BLACK, c);
    dupdate();
}
static uint32_t update_crc(uint32_t crc, uint8_t const *data, unsigned count)
{
    for (unsigned i = 0; i < count; ++i) {
        crc ^= data[i];
        for (unsigned j = 0; j < 8; ++j)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
    }
    return crc;
}
static void be32(uint8_t *p, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i)
        p[i] = (uint8_t)(value >> (24 - 8 * i));
}
static int send_bytes(int pipe, void const *bytes, int count)
{
    timeout_t deadline = timeout_make_ms(10000);
    return usb_write_sync_timeout(pipe, bytes, count, false, &deadline);
}
static int capture(void)
{
    usb_fxlink_header_t frame;
    if (!usb_fxlink_fill_header(&frame, "emu98", "rom", FLASH_SIZE + 20u))
        return -1;
    int pipe = usb_ff_bulk_output();
    uint8_t header[16] = {'E', '9', '8', 'R', 'O', 'M', '1', 0};
    be32(header + 8, 0x80000000u);
    be32(header + 12, FLASH_SIZE);
    if (pipe < 0 || send_bytes(pipe, &frame, sizeof frame) || send_bytes(pipe, header, sizeof header))
        return -1;
    /* Uncached read-only mirror. Copy into RAM so USB never reads flash directly. */
    volatile uint8_t const *flash = (volatile uint8_t const *)0xa0000000u;
    uint32_t crc = 0xffffffffu;
    for (unsigned offset = 0; offset < FLASH_SIZE; offset += CHUNK_SIZE) {
        for (unsigned i = 0; i < CHUNK_SIZE; ++i)
            buffer[i] = flash[offset + i];
        crc = update_crc(crc, buffer, CHUNK_SIZE);
        if (send_bytes(pipe, buffer, CHUNK_SIZE))
            return -1;
    }
    uint8_t trailer[4];
    be32(trailer, ~crc);
    if (send_bytes(pipe, trailer, sizeof trailer))
        return -1;
    timeout_t deadline = timeout_make_ms(10000);
    return usb_commit_sync_timeout(pipe, &deadline);
}
int main(void)
{
    if (gint[HWMPU] != HWMPU_SH7305 || gint[HWCALC] != HWCALC_FX9860G_SH4 ||
        (gint[HWROM] & ~HW_LOADED) != FLASH_SIZE) {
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
    show("Sending 4 MiB...", "Keep cable connected", "");
    int result = capture();
    usb_close();
    show(result ? "Transfer failed" : "Capture sent", "Verify on computer", "Press a key");
    getkey();
    return result != 0;
}
