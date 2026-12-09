/* Shared, host-testable Emu98 capture stream. No allocator or hardware writes. */
#ifndef EMU98_CAPTURE_STREAM_H
#define EMU98_CAPTURE_STREAM_H
#include <stddef.h>
#include <stdint.h>

#define E98_FLASH_SIZE (4u * 1024u * 1024u)
#define E98_CHUNK_SIZE 4096u
#define E98_CAPTURE_SIZE (E98_FLASH_SIZE + 20u)

typedef int (*e98_capture_read)(void *context, uint32_t offset, uint8_t *bytes, size_t count);
typedef int (*e98_capture_write)(void *context, const void *bytes, size_t count);

static inline void e98_put_be32(uint8_t *p, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i)
        p[i] = (uint8_t)(value >> (24 - 8 * i));
}

/* Read exactly the supported flash extent in ascending order, then send its
 * checksum. Any read/write error or cancellation stops before the trailer. */
static inline int e98_capture_stream(void *context, e98_capture_read read_chunk,
                                    e98_capture_write write_chunk, uint8_t *buffer)
{
    uint8_t header[16] = {'E', '9', '8', 'R', 'O', 'M', '1', 0};
    e98_put_be32(header + 8, 0x80000000u);
    e98_put_be32(header + 12, E98_FLASH_SIZE);
    if (write_chunk(context, header, sizeof header))
        return -1;
    uint32_t crc = 0xffffffffu;
    for (uint32_t offset = 0; offset < E98_FLASH_SIZE; offset += E98_CHUNK_SIZE) {
        if (read_chunk(context, offset, buffer, E98_CHUNK_SIZE))
            return -1;
        for (unsigned i = 0; i < E98_CHUNK_SIZE; ++i) {
            crc ^= buffer[i];
            for (unsigned j = 0; j < 8; ++j)
                crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
        }
        if (write_chunk(context, buffer, E98_CHUNK_SIZE))
            return -1;
    }
    uint8_t trailer[4];
    e98_put_be32(trailer, ~crc);
    return write_chunk(context, trailer, sizeof trailer) ? -1 : 0;
}
#endif
