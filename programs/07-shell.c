// 07: OS v1. Boot, take a command, do it, show it, wait for the next one
#include "pi.h"
#include "screen.h"
#include "line.h"
#include "shell.h"

static const struct command table[] = {
    { "help", help },
    { "clear", clear_screen },
    { "echo", echo },
    { 0 } };

void main(void) {
    uart_on();
    screen_on();
    print("OS v1\n");
    shell(table);
}
