ENTRY(reset)
/* APROM only. No startup relocation of .data. */
SECTIONS {
  .text ORIGIN_BASE : ALIGN(512) { KEEP(*(.vectors)) *(.text*) *(.rodata*) . = ALIGN(4); }
  .data : { *(.data*) }
  .bss RAM_BASE (NOLOAD) : { . = ALIGN(4); __start_bss = .; *(.bss*) *(COMMON) . = ALIGN(4); __end_bss = .; }
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.note*) }
  ASSERT(SIZEOF(.data)==0, "initialized data unsupported")
  ASSERT(SIZEOF(.text)<=0x9c00, "would overlap settings")
  ASSERT(SIZEOF(.text)<=MAX_CODE, "code overflow")
  ASSERT(__end_bss <= STACK_TOP-2048, "not enough stack")
}
