#!/bin/sh
# the pretend chip against QEMU's: sh test.sh <work folder> (needs gcc-arm-none-eabi and qemu-user)
O=$1; cd "$(dirname "$0")" || exit 1; mkdir -p "$O"; rm -f "$O"/t-*
gcc -O1 -g -Wall -Wextra -fsanitize=address,undefined run.c ../arm7.c ../fast.c -o "$O/run_san" && gcc -O2 run.c ../arm7.c ../fast.c -o "$O/run" && gcc -Wall -Wextra -g -fsanitize=address,undefined irq.c ../arm7.c ../fast.c -o "$O/irq" && "$O/irq" || exit 1
A="arm-none-eabi-gcc -march=armv4t -mthumb-interwork -msoft-float -ffreestanding -fno-builtin -fomit-frame-pointer -nostdlib -static -Wl,-Ttext=0x20000 -w"
for x in 1 2 3 4; do (python3 gen.py $x > "$O/r$x.s"; for m in arm thumb; do for l in 0 2; do $A -m$m -O$l -DBENCH=0 prog.c b.c "$O/r$x.s" -lgcc -o "$O/t-$x-$m-$l"; done; done) & done; wait
ok=0; n=0
for x in 1 2 3 4; do for m in arm thumb; do for l in 0 2; do
	B="$O/t-$x-$m-$l"; n=$((n+1)); timeout 20 qemu-arm "$B" > "$B.q" 2>&1; timeout 20 "$O/run_san" "$B" > "$B.m" 2> "$B.e"
	if [ "$(wc -l < "$B.q")" = 7 ] && cmp -s "$B.q" "$B.m" && ! grep -q "runtime error" "$B.e"; then ok=$((ok+1)); else echo "DIFF $x $m $l"; paste "$B.q" "$B.m" | head -8; fi
done; done; done
echo "same as QEMU: $ok of $n"
