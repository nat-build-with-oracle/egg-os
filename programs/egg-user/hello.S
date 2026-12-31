// hello.S: a program for Egg OS (21-egg.c). It runs in EL0; the kernel does the printing
    adr  x0, text               // x0: what to print
    mov  x8, #1                 // x8: system call 1, print
    svc  #0
    mov  x8, #2                 // system call 2, exit
    svc  #0
text: .asciz "hello from EL0\n"
