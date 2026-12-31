// peek.S: a program that wants to see the kernel, which lies at 0x80000
    mov  x0, #0x80000           // first it asks the kernel to print its own memory
    mov  x8, #1
    svc  #0
    cbz  x0, done               // 0: it was printed
    adr  x0, no
    mov  x8, #1
    svc  #0
    mov  x1, #0x80000           // then it reads by itself: the MMU refuses, and the kernel stops the program
    ldr  w2, [x1]
    adr  x0, read
    mov  x8, #1
    svc  #0
done:
    mov  x8, #2
    svc  #0
no:   .asciz "the kernel does not print its memory for me\n"
read: .asciz "I have read the kernel\n"
