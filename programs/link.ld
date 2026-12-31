ENTRY(_start)
SECTIONS {
    . = 0x80000;                          /* where QEMU puts a kernel; on a board: kernel_address=0x80000 in config.txt */
    .text : { KEEP(*(.text.start)) *(.text*) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    image_end = .;
    .bss : { . = ALIGN(16); bss_start = .; *(.bss*) *(COMMON) . = ALIGN(16); bss_end = .; }
}
