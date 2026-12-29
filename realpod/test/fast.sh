#!/bin/sh
# the iPod's code on a real (here QEMU's) ARM chip, against the pretend chip: sh fast.sh <test.sh's work folder> (needs gcc-arm-linux-gnueabihf)
O=$1; cd "$(dirname "$0")" || exit 1
C="arm-linux-gnueabihf-gcc -std=gnu99 -O2 -g -static -Wall -Wextra"
$C run.c ../arm7.c ../fast.c -o "$O/run_arm" && $C irq.c ../arm7.c ../fast.c -o "$O/irq_arm" || exit 1
for how in 1 2; do FAST=$how timeout 30 qemu-arm "$O/irq_arm"; done
ls "$O"/t-?-*-[02] | xargs -P 4 -I{} sh -c 'for how in 1 2; do FAST=$how timeout 40 qemu-arm "$1/run_arm" "$2" > "$2.f$how" 2> "$2.e$how"; done' x "$O" {}
for how in 1 2; do n=0; ok=0; for B in "$O"/t-?-*-[02]; do n=$((n+1)); if cmp -s "$B.q" "$B.f$how"; then ok=$((ok+1)); else echo "DIFF $how $B"; paste "$B.q" "$B.f$how" | head -4; tail -2 "$B.e$how"; fi; done; echo "way $how: same as QEMU: $ok of $n"; done
