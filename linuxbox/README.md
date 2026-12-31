# linuxbox

A real Linux on the iPhone 4's screen. It runs in a pretend computer: a program on iOS 4, like the pretend iPod.
The iPhone's own kernel and how the phone starts aren't changed.

- `cpu.c`: the pretend chip (RISC-V, 32 bits). `dev.c`: its serial line, disk, clock and interrupts.
- `term.c`: the text screen. `kbd.c`: the keyboard on the glass. `main.c`: puts it together.
- `gui.c`: the desktop on the glass, on its side, and the finger as a mouse. `glass.h`: how the desktop talks with it.
- `desk/`: the desktop's own programs (`desk.c`: the bar, the dock, Files, Notes, Paint and the others), its letters (`aa.c`) and
  pictures (`pictures.py`). The X server (X.Org) and the windows (JWM) are built from source, with our `sys/xlinuxbox.c` and patches.
- `sys/`: what the Linux is made from. `sys/build.sh` gets the sources and builds the Linux, `sys/build-gui.sh` the desktop. `sys/NOTICE.txt`: the licenses.
- `test/`: `chip.sh` (random programs, against QEMU), `term.py` (random text, against pyte), `glass.py` (a finger types, and
  what Linux did is checked), `desk.py` (the same with the desktop), `install.py` (the commands in `ios3_boot`).

Not tried on a phone yet.
