S = 0x20001A20; /* symbol instead of a cast: gcc then uses it as base for short instructions */
SECTIONS { . = 0x0800DAC4; .text : { *(.text*) *(.rodata*) } /DISCARD/ : { *(.comment) *(.ARM*) }
 .bad : { *(.data*) *(.bss*) } ASSERT(SIZEOF(.bad)==0,"no data allowed") ASSERT(. < 0x0800FC00,"too big") }
