# linuxbox

A real Linux on the iPhone 4's screen. It runs in a pretend computer: a program on iOS 4, like the pretend iPod.
The iPhone's own kernel and how the phone starts aren't changed.

- `cpu.c`: the pretend chip (RISC-V, 32 bits). `dev.c`: its serial line, disk, clock and interrupts.
- `term.c`: the text screen. `kbd.c`: the keyboard on the glass. `main.c`: puts it together.
- `sys/`: what the Linux is made from. `sys/build.sh` gets the sources and builds all of it. `sys/NOTICE.txt`: the licenses.
- `test/`: `chip.sh` (random programs, against QEMU), `term.py` (random text, against pyte), `glass.py` (a finger types, and
  what Linux did is checked), `install.py` (the commands in `ios3_boot`).

Not tried on a phone yet.
