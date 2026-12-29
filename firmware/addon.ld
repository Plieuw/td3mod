S = 0x20001a20; /* RAM of the add-on. A symbol instead of a cast: gcc then uses it as base for short instructions */
SECTIONS {
    . = 0x0800dac4; /* right behind the stock application */
    .text : { *(.text*) *(.rodata*) }
    .bad : { *(.data*) *(.bss*) }
    /DISCARD/ : { *(.comment) *(.ARM*) }
}
ASSERT(SIZEOF(.bad) == 0, "no initialised or loose variables: all RAM is in struct state")
ASSERT(0x0800dac4 + SIZEOF(.text) < 0x0800fc00, "too big")
