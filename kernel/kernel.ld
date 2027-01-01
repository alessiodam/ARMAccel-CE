ENTRY(kernel)
SECTIONS {
  . = 0x20001000;
  .text : { *(.text.kernel) *(.text*) *(.rodata*) *(.data*) *(.bss*) }
}
