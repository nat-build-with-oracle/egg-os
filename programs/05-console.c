// 05: letters on the screen; more lines than it has rows, so it scrolls
#include "pi.h"
#include "screen.h"

void main(void) {
    screen_on();
    print("Hello from the kernel\n");
    for (u32 n = 1; n <= 100; n++) { print("line "); print_number(n); print("\n"); }
    for (u32 n = 0; n < 90; n++) print_char('0' + n % 10);              // longer than a row
    print("\nready");
}
