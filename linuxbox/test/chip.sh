#!/bin/sh
# the pretend chip against QEMU's: sh chip.sh <build.sh's work folder> <its system folder> <programs>
cd "$(dirname "$0")" || exit 1; O=$(cd "$1" && pwd); Y=$(cd "$2" && pwd); N=${3:-3000}; T=$O/chip; rm -rf "$T"; mkdir -p "$T/x/bin"
"$O/bin/bb-gcc" -O1 -Wall -Wextra chip.c -o "$T/x/bin/chip" -s || exit 1
(cd "$T/x"; find . | cpio -o -H newc --quiet | gzip -9 > ../x.gz); cat "$Y/initrd.gz" "$T/x.gz" > "$T/initrd.gz"
timeout 60 qemu-riscv32 "$T/x/bin/chip" $N > "$T/q" & 
one() { gcc -std=gnu99 $2 -Wall -Wextra -DCOUNT ../cpu.c ../dev.c con.c -o "$T/con$1" && truncate -s 1M "$T/d$1" && timeout 100 "$T/con$1" "$Y/Image" "$T/initrd.gz" "$Y/linuxbox.dtb" "$T/d$1" 90 '\t1.5' "chip $N > /tmp/a; echo; cat /tmp/a; echo END; poweroff -f\\n" > "$T/o$1" 2>&1; tr -d '\r' < "$T/o$1" | grep -v '^\[' | sed -n '/^chip/,/^soft/p' | grep -v '> /tmp' > "$T/t$1"; }
one 1 "-O2" & one 2 "-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all" & wait
R=0; for i in 1 2; do if [ -s "$T/q" ] && cmp -s "$T/q" "$T/t$i"; then echo "chip $i: the same as QEMU"; else echo "chip $i: BAD"; diff "$T/q" "$T/t$i" | head -5; R=1; fi; tail -1 "$T/o$i"; done; exit $R
