ENTRY(_start)
SECTIONS {
 . = 0x00300200;
 .text : { KEEP(*(.text.entry)) *(.text .text.*) }
 .rodata : ALIGN(4) { *(.rodata .rodata.*) }
 .data : { *(.data .data.*) }
 .bss : { *(.bss .bss.* COMMON) }
 /DISCARD/ : { *(.comment .note* .eh_frame* .gnu*) }
 ASSERT(SIZEOF(.data)==0,"mutable data not allowed")
 ASSERT(SIZEOF(.bss)==0,"static RAM not allowed")
 ASSERT(_start==0x00300200,"bad entry")
}
