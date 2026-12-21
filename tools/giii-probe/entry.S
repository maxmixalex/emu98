    .section .text.entry,"ax"
    .balign 4
    .global _start
_start:
    mov.l 1f,r0
    jmp @r0
    nop
    .balign 4
1:  .long E98_ENTRY
    .text
    .macro sc name,num
    .balign 4
    .global \name
\name:
    mov.l 1f,r2
    mov.l 2f,r0
    jmp @r2
    nop
    .balign 4
1:  .long 0x80010070
2:  .long \num
    .endm
    sc E98_CLEAR,0x143
    sc E98_SHOW,0x28
    sc E98_PRINT,0x150
    sc E98_KEY,0x90f
#ifndef E98_Q_ONLY
    sc E98_CREATE,0x434
    sc E98_OPEN,0x42c
    sc E98_CLOSE,0x42d
    sc E98_WRITE,0x435
    sc E98_READ,0x432
    sc E98_SIZE,0x42f
#endif
