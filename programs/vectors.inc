// vectors.inc: where the CPU goes when something happens. The registers of the one it interrupts go onto the stack, then C decides
.macro save                         // 272 byte: x0 to x30, ELR, SPSR
    sub  sp, sp, #272
    stp  x0, x1, [sp]
    stp  x2, x3, [sp, #16]
    stp  x4, x5, [sp, #32]
    stp  x6, x7, [sp, #48]
    stp  x8, x9, [sp, #64]
    stp  x10, x11, [sp, #80]
    stp  x12, x13, [sp, #96]
    stp  x14, x15, [sp, #112]
    stp  x16, x17, [sp, #128]
    stp  x18, x19, [sp, #144]
    stp  x20, x21, [sp, #160]
    stp  x22, x23, [sp, #176]
    stp  x24, x25, [sp, #192]
    stp  x26, x27, [sp, #208]
    stp  x28, x29, [sp, #224]
    mrs  x0, elr_el1                // where it was
    mrs  x1, spsr_el1               // and in which state
    stp  x30, x0, [sp, #240]
    str  x1, [sp, #256]
.endm
.macro load
    ldp  x30, x0, [sp, #240]
    ldr  x1, [sp, #256]
    msr  elr_el1, x0
    msr  spsr_el1, x1
    ldp  x28, x29, [sp, #224]
    ldp  x26, x27, [sp, #208]
    ldp  x24, x25, [sp, #192]
    ldp  x22, x23, [sp, #176]
    ldp  x20, x21, [sp, #160]
    ldp  x18, x19, [sp, #144]
    ldp  x16, x17, [sp, #128]
    ldp  x14, x15, [sp, #112]
    ldp  x12, x13, [sp, #96]
    ldp  x10, x11, [sp, #80]
    ldp  x8, x9, [sp, #64]
    ldp  x6, x7, [sp, #48]
    ldp  x4, x5, [sp, #32]
    ldp  x2, x3, [sp, #16]
    ldp  x0, x1, [sp]
    add  sp, sp, #272
.endm
.macro place to                     // one of 16, each has room for 32 instructions
    b    \to
    .balign 128
.endm
.balign 2048
vectors:
    .rept 4
    place .                         // not used
    .endr
    place on_fault                  // +0x200: from EL1, an instruction could not be done
    place on_irq                    // +0x280: from EL1, IRQ
    .rept 2
    place .
    .endr
    place on_fault                  // +0x400: from EL0, svc and faults
    place on_irq                    // +0x480: from EL0, IRQ
    .rept 6
    place .
    .endr
on_irq:
    save
    mov  x0, sp
    bl   irq                        // in C. It says on which stack to go on
    mov  sp, x0
    load
    eret
on_fault:
    save
    mov  x0, sp                     // the saved registers
    mrs  x1, esr_el1                // what happened
    mrs  x2, far_el1                // with which address
    bl   fault
    load
    eret
