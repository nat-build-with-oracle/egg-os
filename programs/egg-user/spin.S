// spin.S: a program that never gives way. The timer takes the CPU from it all the same, and Ctrl-C ends it
    adr  x0, text
    mov  x8, #1
    svc  #0
    b    .
text: .asciz "spinning, Ctrl-C stops me\n"
