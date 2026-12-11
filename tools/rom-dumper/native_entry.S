/* Renesas SuperH ABI, original CASIOWIN dispatcher. */
    .section .text.entry,"ax"
    .balign 4
    .global _start
_start:
    mov.l 1f,r0
    jmp @r0
    nop
    .balign 4
1:  .long E98_C_ENTRY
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
    sc E98_CLEAR,0x0143
    sc E98_SHOW,0x0028
    sc E98_PRINT,0x0150
    sc E98_KEY,0x090f
    sc E98_OPEN,0x028d
    sc E98_CLOSE,0x028e
    sc E98_READ,0x0290
    sc E98_SEND,0x0293
    sc E98_SELECTOR,0x0299
