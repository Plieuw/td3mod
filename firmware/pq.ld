SECTIONS { . = 0x0800DAC4; .text : { *(.text*) *(.rodata*) } /DISCARD/ : { *(.comment) *(.ARM*) }
 .bad : { *(.data*) *(.bss*) } ASSERT(SIZEOF(.bad)==0,"no data allowed") ASSERT(. < 0x0800FC00,"too big") }
