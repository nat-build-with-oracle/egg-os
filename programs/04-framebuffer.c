// 04: ask the firmware for a picture of 640 x 480, fill it, draw a rectangle
#include "pi.h"
#include "screen.h"

void main(void) {
    screen_on();
    box(0, 0, 640, 480, 0x2060C0);
    box(220, 180, 200, 120, 0xFFFFFF);
}
