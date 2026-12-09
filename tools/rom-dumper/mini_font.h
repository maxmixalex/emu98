/* Decode the native fx-9860G mini font (syscall 0x137). No font data bundled. */
#ifndef E98_MINI_FONT_H
#define E98_MINI_FONT_H
#include <stdint.h>

struct e98_mini_glyph {
    uint8_t advance;
    uint8_t rows[5];
};

/* Native narrow glyphs use five high-first nibbles; wider glyphs use five
   high-first bytes. The returned width is the character advance. */
static inline int e98_mini_decode(struct e98_mini_glyph *out, int width,
                                 uint8_t const *bitmap)
{
    if (width < 1 || width > 8 || !bitmap)
        return 0;
    out->advance = (uint8_t)width;
    for (unsigned y = 0; y < 5; ++y) {
        if (width <= 4)
            out->rows[y] = (uint8_t)((y & 1u) ? (unsigned)bitmap[y / 2] << 4 : bitmap[y / 2] & 0xf0u);
        else
            out->rows[y] = bitmap[y];
    }
    return 1;
}
#endif
