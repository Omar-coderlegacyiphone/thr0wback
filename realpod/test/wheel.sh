#!/bin/sh
# does it find the wheel's line by itself? wheel.sh <realpod> <work folder> (needs gcc-arm-none-eabi)
P=$1; O=$2; cd "$(dirname "$0")" || exit 1; mkdir -p "$O"; good=0; n=0
one() { # <name> <what it should say> <flags>
	d="$O/$1"; w=$2; shift 2; mkdir -p "$d"
	arm-none-eabi-gcc -marm -O2 "$@" -march=armv4t -mthumb-interwork -msoft-float -ffreestanding -fno-builtin -fomit-frame-pointer -nostdlib -static -Wl,-Ttext=0x10000400 -Wl,--section-start=.start=0x10000000 -Wl,--section-start=.known=0x10159aec wheel.c -lgcc -o "$d/w.elf" 2>/dev/null && arm-none-eabi-objcopy -O binary "$d/w.elf" "$d/w.bin" || exit 1
	python3 -I - "$d/w.bin" "$d/software.bin" <<'Q'
import struct, sys
b = open(sys.argv[1], 'rb').read() + bytes(65536)
h = bytearray(0x4400); h[0x100:0x10c] = b']ih[' + struct.pack('<IHH', 0x4000, 0x10c, 3)
h[0x4200:0x4228] = b'!ATAsoso' + struct.pack('<8I', 0, 0x4200, len(b), 0x10000000, 0, 0, 0, 0xffffffff)
open(sys.argv[2], 'wb').write(h + b)
Q
	truncate -s 64M "$d/disk.img"; rm -f "$d/way.txt"
	timeout 100 "$P" try "$d" 1 > "$d/out.txt" 2>&1
	if grep -q "^the best way: .*$w" "$d/out.txt"; then echo "ok $d: $(grep '^the best' "$d/out.txt")" > "$d/ok"; else rm -f "$d/ok"; fi
}
one l40 "line 0, step 0, call 0, the wheel works" -DLINE=40 & one l36 "isn't heard yet" -DLINE=36 & one l63 "isn't heard yet" -DLINE=63 & one look "line 0, step 0, call 0, the wheel works" -DLINE=0 & one off "line -1, step 0, call 0, the wheel works" -DLINE=40 -DOFF & wait
one gate "line 0, step [1-9a-f][0-9a-f]*, call 0, the wheel works" -DLINE=40 -DGATE=1 & one gate2 "line 0, step [1-9a-f][0-9a-f]*, call 0, the wheel works" -DLINE=40 -DGATE=1 -Os & one table "line .*, step 0, call [1-9a-f][0-9a-f]*, the wheel works" -DLINE=40 -DGATE=1 -DTABLE & wait
one known "2, line 0, step 159af4, call 0, the wheel works" -DLINE=40 -DKNOWN & one needs "258, line 0, step 159af4, call 0, the wheel works" -DLINE=40 -DKNOWN -DNEEDS & one sleeps "2, line 0, step 159af4, call 0, the wheel works" -DLINE=40 -DKNOWN -DSLEEPS & one playoff "2, line 0, step 159af4, call 0, the wheel works" -DLINE=40 -DKNOWN -DPLAYOFF & wait
cat "$O"/*/ok; echo "wheel: $(ls "$O"/*/ok | wc -l) of 12"
