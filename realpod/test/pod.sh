#!/bin/sh
# the pretend iPod's parts: sh pod.sh <work folder> (needs gcc-arm-none-eabi)
O=$1; cd "$(dirname "$0")" || exit 1; mkdir -p "$O"
gcc -std=gnu99 -O1 -g -Wall -Wextra -fsanitize=address,undefined pod.c ../ipod.c ../arm7.c ../fast.c -o "$O/pod_san" || exit 1
good=0; n=0; truncate -s 64M "$O/parts.img"
for m in "-marm -O2" "-mthumb -O2" "-marm -O0" "-mthumb -Os"; do n=$((n+1))
	arm-none-eabi-gcc $m -march=armv4t -mthumb-interwork -msoft-float -ffreestanding -fno-builtin -fomit-frame-pointer -nostdlib -static -Wl,-Ttext=0x10000400 -Wl,--section-start=.start=0x10000000 parts.c -lgcc -o "$O/parts.elf" && arm-none-eabi-objcopy -O binary "$O/parts.elf" "$O/parts.bin" || exit 1
	python3 -I - "$O/parts.bin" "$O/parts.fw" <<'P'
import struct, sys
b = open(sys.argv[1], 'rb').read() + bytes(65536)
h = bytearray(0x4400); h[0x100:0x10c] = b']ih[' + struct.pack('<IHH', 0x4000, 0x10c, 3)
h[0x4200:0x4228] = b'!ATAsoso' + struct.pack('<8I', 0, 0x4200, len(b), 0x10000000, 0, 0, 0, 0xffffffff)
open(sys.argv[2], 'wb').write(h + b)
P
	timeout 40 "$O/pod_san" "$O/parts.fw" "$O/parts.img" 2000 "$O/parts.pgm" > "$O/parts.txt" 2>&1
	if grep -q "^done" "$O/parts.txt" && ! grep -qE "BAD|runtime error|Sanitizer" "$O/parts.txt"; then good=$((good+1)); else echo "$m:"; cat "$O/parts.txt"; fi
done
echo "parts: $good of $n; $(grep -c ' ok$' "$O/parts.txt") things each"
