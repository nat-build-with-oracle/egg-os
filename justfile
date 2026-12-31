# Egg OS: an operating system for the Raspberry Pi 3, from its first instruction
#   just prove          build every program and talk to it in the emulated Raspberry Pi
#   just screen 7       OS v1 in a window: type into the terminal
#   just page 1         chapter 1 of the course, as text

_list:
    @just --justfile '{{ source_file() }}' --list --unsorted

# Build the programs and talk to each in the emulator. Only some: just prove 14 16
[group('programs')]
prove *numbers:
    @python3 -I programs/pi.py prove {{ numbers }}

# What QEMU does not have, as models on this computer: hubs, slow keyboards, LAN adapters, a card that fails
[group('programs')]
models:
    @python3 tests/run.py usb
    @python3 tests/run.py lan
    @python3 tests-sd/run.py

# One program; this terminal is its serial line: just run 6, then type. Stop: Ctrl-A, then X
[group('programs')]
run number:
    @python3 -I programs/pi.py run {{ number }}

# The same, with its monitor in a window: just screen 7
[group('programs')]
screen number:
    @python3 -I programs/pi.py run {{ number }} screen

# A folder with everything an SD card for the real board needs: just card 7
[group('programs')]
card number:
    @python3 -I programs/pi.py card {{ number }}

# A folder for a network boot loader, without writing a card: just lan 4 egg
[group('programs')]
lan number *more:
    @python3 -I programs/pi.py lan {{ number }} {{ more }}

# The instructions of a program: just dis 1
[group('programs')]
dis number:
    @python3 -I programs/pi.py dis {{ number }}

# All loops and chapters of the course
[group('course')]
contents:
    @python3 tools/page.py COURSE.md

# The map of a loop: just loop 1
[group('course')]
loop number:
    @python3 tools/page.py COURSE.md loop {{ number }}

# A chapter, or several: just page 1, just page 1 3
[group('course')]
page first last=first:
    @python3 tools/page.py COURSE.md {{ first }} {{ last }}

# Does every piece of code in the course stand in its file, and does every line of a diagram meet the next one? --fix writes new line numbers
[group('course')]
check *fix:
    @python3 tools/check.py COURSE.md {{ fix }}

# Does what each lesson asks the reader to try, in a copy, and looks whether the lesson says the truth: just tries, just tries 7
[group('course')]
tries *numbers:
    @python3 tools/tries.py {{ numbers }}
