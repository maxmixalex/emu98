/* Native CASIOWIN USB transport for E98Dump. Shared with the host receiver. */
#ifndef E98_NATIVE_WIRE_H
#define E98_NATIVE_WIRE_H
#include "capture_stream.h"

#define E98_NATIVE_HEADER_SIZE 44u
#define E98_NATIVE_ACK 0x06u
#define E98_NATIVE_PROBE_SIZE 6u
/* The normal, read-only Protocol 7 initial check. An ordinary OS answers with
 * its normal ACK; E98Dump answers with the distinctive fxlink ROM header. */
static const uint8_t e98_native_probe[E98_NATIVE_PROBE_SIZE] = {5, '0', '0', '0', '7', '0'};
static inline void e98_native_header(uint8_t h[E98_NATIVE_HEADER_SIZE])
{
    for (unsigned i = 0; i < E98_NATIVE_HEADER_SIZE; ++i)
        h[i] = 0;
    static const uint32_t words[] = {0x100u, E98_CAPTURE_SIZE, E98_CHUNK_SIZE};
    for (unsigned j = 0; j < 3; ++j)
        for (unsigned i = 0; i < 4; ++i)
            h[j * 4 + i] = (uint8_t)(words[j] >> (8 * i));
    h[12] = 'e'; h[13] = 'm'; h[14] = 'u'; h[15] = '9'; h[16] = '8';
    h[28] = 'r'; h[29] = 'o'; h[30] = 'm';
}
#endif
