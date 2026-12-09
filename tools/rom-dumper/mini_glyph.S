/* Read-only CASIOWIN GetMiniGlyph(short, short *) syscall, fx-9860G. */
    .text
    .balign 4
    .global _e98_os_mini_glyph
    .type _e98_os_mini_glyph,@function
_e98_os_mini_glyph:
    mov.l .Lcall,r0
    mov.l .Lentry,r2
    jmp @r2
    nop
    .balign 4
.Lcall:
    .long 0x137
.Lentry:
    .long 0x80010070
    .size _e98_os_mini_glyph,.-_e98_os_mini_glyph
