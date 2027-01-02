ENTRY(Reset_Handler)
MEMORY {
  FLASH (rx)  : ORIGIN = 0x00002000, LENGTH = 0x3e000
  RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 0x1000
}
_estack = 0x20007ff8;
SECTIONS {
  .text : { KEEP(*(.vectors)) *(EXCLUDE_FILE(*keccak_permute.o *sha2small.o) .text*) *(.rodata*) . = ALIGN(4); } > FLASH
  .ARM.exidx : { *(.ARM.exidx*) } > FLASH
  .data : { _sdata = .; *(.data*) *(.text.keccak_permute .text.br_sha2small_round) . = ALIGN(4); _edata = .; } > RAM AT> FLASH
  .text.rest : { *(.text*) . = ALIGN(4); } > FLASH
  .firmware_version : { KEEP(*(.firmware_version)) } > FLASH
  _sidata = LOADADDR(.data);
  .bss (NOLOAD) : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
}
