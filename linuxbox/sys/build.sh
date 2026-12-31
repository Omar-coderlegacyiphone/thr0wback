#!/bin/sh
# Makes the Linux that linuxbox starts, from source, on Ubuntu 24.04: sh build.sh <work folder> <where to put it>
# Needs: linux-source-6.8.0 gcc-riscv64-linux-gnu gcc-riscv64-unknown-elf flex bison bc libelf-dev libssl-dev device-tree-compiler cpio e2fsprogs curl
# Nothing in Linux, BusyBox, musl or Lua is changed: their settings are linux.config and busybox.config here.
set -e
HERE=$(cd "$(dirname "$0")" && pwd); mkdir -p "$1/dl" "$1/src" "$1/bin" "$2"; O=$(cd "$1" && pwd); TO=$(cd "$2" && pwd); P=http://archive.ubuntu.com/ubuntu/pool; J=$(nproc)
get() { [ -s "$O/dl/$1" ] || curl -fsSL -o "$O/dl/$1" "$P/$2"; }
get musl_1.2.5.tgz universe/m/musl/musl_1.2.5.orig.tar.gz; get busybox.tbz main/b/busybox/busybox_1.36.1.orig.tar.bz2; get lua5.4_5.4.6.orig.tar.gz universe/l/lua5.4/lua5.4_5.4.6.orig.tar.gz
cd "$O/src"
[ -d musl-1.2.5 ] || tar xzf ../dl/musl_1.2.5.tgz
[ -d busybox-1.36.1 ] || tar xjf ../dl/busybox.tbz
ls -d lua-5.4* >/dev/null 2>&1 || tar xzf ../dl/lua5.4_5.4.6.orig.tar.gz
[ -d linux-source-6.8.0 ] || tar xjf /usr/src/linux-source-6.8.0/linux-source-6.8.0.tar.bz2
# the tools: Ubuntu's 64-bit RISC-V compiler, told to make 32-bit programs
cp "$(riscv64-unknown-elf-gcc -march=rv32ima -mabi=ilp32 -print-libgcc-file-name)" "$O/bin/libgcc.a"
printf '#!/bin/sh\nexec riscv64-linux-gnu-gcc -march=rv32ima_zicsr_zifencei -mabi=ilp32 "$@"\n' > "$O/bin/rv32-gcc"
cat > "$O/bin/bb-gcc" <<X
#!/bin/sh
L=$O/sys/lib; c=0; for a in "\$@"; do case \$a in -c|-E|-S|-r) c=1;; esac; done
B="$O/bin/rv32-gcc -nostdinc -isystem $O/sys/include -isystem $(dirname "$(riscv64-linux-gnu-gcc -print-file-name=include/stdarg.h)") -fno-pic -fno-pie -fno-stack-protector -U_FORTIFY_SOURCE"
[ \$c = 1 ] && exec \$B "\$@"
exec \$B -nostdlib -static -no-pie "\$L/crt1.o" "\$L/crti.o" "\$@" -L\$L -Wl,--start-group -lc $O/bin/libgcc.a -Wl,--end-group "\$L/crtn.o"
X
chmod +x "$O/bin/rv32-gcc" "$O/bin/bb-gcc"; for t in ar ranlib strip objcopy nm ld objdump as; do for p in rv32 bb; do ln -sf "$(which riscv64-linux-gnu-$t)" "$O/bin/$p-$t"; done; done
if [ ! -s "$O/sys/lib/libc.a" ]; then (cd musl-1.2.5; CC=$O/bin/rv32-gcc CROSS_COMPILE=$O/bin/rv32- LIBCC=$O/bin/libgcc.a CFLAGS=-Os ./configure --target=riscv32 --prefix="$O/sys" --disable-shared; make -j$J; make install); fi
# Linux
M="make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- KBUILD_BUILD_USER=omar KBUILD_BUILD_HOST=thr0wback O=$O/k"
(cd linux-source-6.8.0; cmp -s "$HERE/linux.config" "$O/k/from" || { KCONFIG_ALLCONFIG=$HERE/linux.config $M allnoconfig; }; $M INSTALL_HDR_PATH="$O/sys" headers_install; $M -j$J Image; cp "$HERE/linux.config" "$O/k/from")
# the commands, Lua, and our game
(cd busybox-1.36.1; [ -f busybox ] || { cp "$HERE/busybox.config" .config; yes "" | make oldconfig >/dev/null 2>&1; make -j$J CROSS_COMPILE="$O/bin/bb-" busybox; }; make CROSS_COMPILE="$O/bin/bb-" busybox.links)
(cd lua-5.4*/src; [ -s "$O/lua" ] || { rm -f *.o; for f in *.c; do [ $f = luac.c ] || echo $f; done | xargs -P$J -I{} "$O/bin/bb-gcc" -Os -DLUA_USE_POSIX -c {}; "$O/bin/bb-gcc" *.o -o "$O/lua" -s; })
"$O/bin/bb-gcc" -Os -Wall -Wextra "$HERE/snake.c" -o "$O/snake" -s
# its first files
R=$O/root; rm -rf "$R"; mkdir -p "$R/bin" "$R/sbin" "$R/usr/bin" "$R/usr/sbin" "$R/etc" "$R/proc" "$R/sys" "$R/dev" "$R/tmp" "$R/home" "$R/root" "$R/usr/share" "$R/desk"
cp busybox-1.36.1/busybox "$O/lua" "$O/snake" "$R/bin/"; cp "$HERE/init" "$R/init"; chmod 755 "$R/init" "$R"/bin/*; cp "$HERE/inittab" "$HERE/profile" "$HERE/motd" "$R/etc/"; cp "$HERE/guess.lua" "$R/usr/share/"
echo "root::0:0:root:/home:/bin/sh" > "$R/etc/passwd"; echo "root:x:0:" > "$R/etc/group"
for a in $(cat busybox-1.36.1/busybox.links); do [ -e "$R$a" ] || ln -s /bin/busybox "$R$a"; done
[ -L "$R/bin/sh" ] # (no shell: stop here)
mknod "$R/dev/console" c 5 1
(cd "$R"; find . -exec touch -h -d @1700000000 {} +; find . | LC_ALL=C sort | cpio -o -H newc --quiet --reproducible -R 0:0 | gzip -9n) > "$TO/initrd.gz"
cp "$O/k/arch/riscv/boot/Image" "$TO/Image"; dtc -q -I dts -O dtb "$HERE/linuxbox.dts" -o "$TO/linuxbox.dtb"
rm -f "$O/home.img"; truncate -s 32M "$O/home.img"; E2FSPROGS_FAKE_TIME=1700000000 mkfs.ext4 -q -F -b 1024 -m 0 -L home -U 74687230-7762-6163-6b00-000000000001 -E hash_seed=74687230-7762-6163-6b00-000000000002,lazy_itable_init=0,root_owner=0:0 "$O/home.img"; python3 -I "$HERE/pack.py" "$O/home.img" "$TO/home.pack"
cp "$HERE/NOTICE.txt" "$HERE/OFL.txt" "$TO/"; chmod 644 "$TO"/*
ls -la "$TO"
