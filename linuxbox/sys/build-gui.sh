#!/bin/sh
# Makes the desktop of linuxbox's Linux, from source, after build.sh: sh build-gui.sh <build.sh's work folder> <where to put desktop.img>
# Needs also: meson ninja-build gperf gettext autopoint xsltproc xutils-dev libtool x11-xkb-utils xkb-data python3-pil fonts-inter fonts-dejavu-mono
# The X server is xorg-server with our small screen and mouse part (xlinuxbox.c), and jwm draws our smooth letters (jwm.patch); the others aren't changed. What's from where: NOTICE.txt
set -e # (some programs keep the name of the folder they were made in: it's always /var/tmp/linuxbox-gui, a link)
HERE=$(cd "$(dirname "$0")" && pwd); O=$(cd "$1" && pwd -P); TO=$(cd "$2" && pwd); P=http://archive.ubuntu.com/ubuntu/pool; J=$(nproc); ln -sfn "$O" /var/tmp/linuxbox-gui; O=/var/tmp/linuxbox-gui; G=$O/gsys; mkdir -p "$O/gdl" "$O/gsrc" "$O/gb" "$G/lib" "$G/include"
export PKG_CONFIG_LIBDIR="$G/lib/pkgconfig:$G/share/pkgconfig" PATH="$O/bin:$PATH" ACLOCAL_PATH="$G/share/aclocal"
cat > "$O/gdl/urls" <<X
main/x/xorgproto/xorgproto_2023.2.orig.tar.gz
universe/x/xcb-proto/xcb-proto_1.16.0.orig.tar.gz
main/libx/libxau/libxau_1.0.9.orig.tar.gz
main/libx/libxdmcp/libxdmcp_1.1.3.orig.tar.gz
main/libx/libxcb/libxcb_1.15.orig.tar.gz
main/x/xtrans/xtrans_1.4.0.orig.tar.gz
main/libx/libx11/libx11_1.8.7.orig.tar.gz
main/libx/libxext/libxext_1.3.4.orig.tar.gz
main/libx/libxrender/libxrender_0.9.10.orig.tar.gz
main/libx/libxkbfile/libxkbfile_1.1.0.orig.tar.gz
main/libx/libxfont/libxfont_2.0.6.orig.tar.gz
main/libf/libfontenc/libfontenc_1.1.8.orig.tar.gz
main/z/zlib/zlib_1.3.dfsg.orig.tar.xz
main/p/pixman/pixman_0.42.2.orig.tar.gz
main/x/xorg-server/xorg-server_21.1.12.orig.tar.gz
main/libm/libmd/libmd_1.1.0.orig.tar.xz
main/libp/libpng1.6/libpng1.6_1.6.43.orig.tar.gz
universe/j/jwm/jwm_2.4.3.orig.tar.gz
X
while read u; do f=$O/gdl/${u##*/}; [ -s "$f" ] || curl -fsSL -o "$f" "$P/$u"; [ -e "$f.in" ] || { tar xf "$f" -C "$O/gsrc"; : > "$f.in"; }; done < "$O/gdl/urls"
cat > "$O/bin/gui-gcc" <<X
#!/bin/sh
O=$O; c=0; g=1; for a in "\$@"; do case \$a in -c|-E|-S|-r) c=1;; *--start-group*) g=0;; --version|-v|-V|-dump*|-print*|-Wl,--version|-qversion|-version) exec \$O/bin/rv32-gcc "\$@";; esac; done
B="\$O/bin/rv32-gcc -nostdinc -isystem \$O/gsys/include -isystem \$O/sys/include -isystem $(dirname "$(riscv64-linux-gnu-gcc -print-file-name=include/stdarg.h)") -fno-pic -fno-pie -fno-stack-protector -U_FORTIFY_SOURCE -D_GNU_SOURCE"
[ \$c = 1 ] && exec \$B "\$@"
L=\$O/sys/lib; N="-nostdlib -static -no-pie -Wl,--gc-sections"
[ \$g = 1 ] && exec \$B \$N "\$L/crt1.o" "\$L/crti.o" -Wl,--start-group "\$@" -L\$O/gsys/lib -L\$L -lc \$O/bin/libgcc.a -Wl,--end-group "\$L/crtn.o"
exec \$B \$N "\$L/crt1.o" "\$L/crti.o" "\$@" -L\$O/gsys/lib -L\$L -Wl,--start-group -lc \$O/bin/libgcc.a -Wl,--end-group "\$L/crtn.o"
X
chmod +x "$O/bin/gui-gcc"; for t in ar ranlib strip objcopy nm ld objdump as; do ln -sf "$(which riscv64-linux-gnu-$t)" "$O/bin/gui-$t"; done
OPT="-Os -ffunction-sections -fdata-sections -w"
# au <source folder> <settings>...: ./configure, make, make install (once)
au() { n=$1; shift; [ -e "$O/gb/$n.done" ] && return; rm -rf "$O/gb/$n"; mkdir -p "$O/gb/$n"; for c in $(find "$O/gsrc/$n" -name config.sub); do cp /usr/share/misc/config.sub /usr/share/misc/config.guess "$(dirname "$c")/"; done
	(if [ "$IN" ]; then cp -r "$O/gsrc/$n/." "$O/gb/$n/"; C=.; else C=$O/gsrc/$n; fi; cd "$O/gb/$n"; "$C/configure" --host=riscv32-linux-musl --prefix="$G" --enable-static --disable-shared CC=gui-gcc AR=gui-ar RANLIB=gui-ranlib STRIP=gui-strip NM=gui-nm OBJDUMP=gui-objdump LD=gui-ld CC_FOR_BUILD=gcc CFLAGS="${CF:-$OPT}" "$@"; make -j$J; make install) > "$O/gb/$n.log" 2>&1 || { echo "BAD: $n (see $O/gb/$n.log)"; tail -5 "$O/gb/$n.log"; exit 1; }; : > "$O/gb/$n.done"; echo "$n"; }
cat > "$O/gb/cross.txt" <<X
[binaries]
c = 'gui-gcc'
ar = 'gui-ar'
strip = 'gui-strip'
pkg-config = 'pkg-config'
[host_machine]
system = 'linux'
cpu_family = 'riscv32'
cpu = 'riscv32'
endian = 'little'
X
N="--disable-specs --without-xmlto --without-fop --without-xsltproc --disable-docs"
au xorgproto-2023.2; au xtrans-1.4.0 $N; au xcb-proto-1.16.0
done_() { for n in "$@"; do [ -e "$O/gb/$n.done" ] || exit 1; done; }
[ -e "$O/gb/zlib.done" ] || (cd "$O"/gsrc/zlib-1.3.dfsg; CC=gui-gcc AR=gui-ar RANLIB=gui-ranlib CFLAGS="$OPT" ./configure --static --prefix="$G" >/dev/null; make -j$J libz.a >/dev/null 2>&1; cp libz.a "$G/lib/"; cp zlib.h zconf.h "$G/include/"; mkdir -p "$G/lib/pkgconfig"; printf 'Name: zlib\nDescription: z\nVersion: 1.3\nLibs: -L%s/lib -lz\nCflags: -I%s/include\n' "$G" "$G" > "$G/lib/pkgconfig/zlib.pc"; : > "$O/gb/zlib.done")
au libXau-1.0.9 & au libXdmcp-1.1.3 $N & au libmd-1.1.0 & au libfontenc-1.1.8 & wait; done_ libXau-1.0.9 libXdmcp-1.1.3 libmd-1.1.0 libfontenc-1.1.8
sed -i 's/if namecount\[tname\] > 1:/if namecount.get(tname, 0) > 1:/' "$O/gsrc/libxcb-1.15/src/c_client.py" # (only for its comments: it stops at a name of the newer xcb-proto)
au libxcb-1.15 $N --disable-devel-docs --without-doxygen
au libX11-1.8.7 $N --disable-xf86bigfont --disable-composecache --disable-xcms --disable-loadable-xcursor --disable-malloc0returnsnull
au libXext-1.3.4 $N --disable-malloc0returnsnull & au libxkbfile-1.1.0 & au libXfont2-2.0.6 --disable-freetype --disable-fc --disable-ipv6 $N & CPPFLAGS="-I$G/include" LDFLAGS="-L$G/lib" au libpng-1.6.43 & wait
done_ libXext-1.3.4 libxkbfile-1.1.0 libXfont2-2.0.6 libpng-1.6.43
# the X server
CF="-O2 -ffunction-sections -fdata-sections -w" au pixman-0.42.2 --disable-gtk --disable-libpng --disable-openmp --disable-gcc-inline-asm
X=$O/gsrc/xorg-server-21.1.12; [ -e "$X/hw/kdrive/linuxbox" ] || patch -d "$X" -p1 -s < "$HERE/xorg-server.patch"
cp "$HERE/xlinuxbox.c" "$HERE/../glass.h" "$X/hw/kdrive/linuxbox/"
if [ ! -e "$O/gb/xserver.done" ]; then
	rm -rf "$O/gb/xs"; (cd "$X"; meson setup "$O/gb/xs" --cross-file "$O/gb/cross.txt" --prefix /usr -Doptimization=2 -Ddebug=false -Db_staticpic=false -Dc_args="-ffunction-sections -fdata-sections -w" -Dxorg=false -Dxephyr=true -Dxvfb=false -Dxnest=false -Dxwin=false -Dxquartz=false \
		-Dglamor=false -Dglx=false -Dxdmcp=false -Dxdm-auth-1=false -Dsecure-rpc=false -Dipv6=false -Dinput_thread=false -Dxkb_dir=/desk/xkb -Dxkb_output_dir=/desk/xkb -Dxkb_bin_dir=/desk/bin -Ddefault_font_path=built-ins \
		-Dudev=false -Dudev_kms=false -Dhal=false -Dsystemd_logind=false -Dvgahw=false -Dxf86bigfont=false -Dscreensaver=true -Dxace=false -Dxselinux=false -Dxinerama=false -Dxv=false -Dxvmc=false -Ddga=false -Dlinux_apm=false -Dlinux_acpi=false \
		-Dmitshm=false -Dagp=false -Dsha1=libmd -Ddri1=false -Ddri2=false -Ddri3=false -Ddrm=false -Dint10=false -Dpciaccess=false -Dxf86-input-inputtest=false -Dlisten_tcp=false -Dlisten_unix=true -Dlisten_local=false -Ddocs=false -Ddevel-docs=false) > "$O/gb/xs.log" 2>&1 || { tail -20 "$O/gb/xs.log"; exit 1; }
	: > "$O/gb/xserver.done"
fi
ninja -C "$O/gb/xs" hw/kdrive/linuxbox/Xlinuxbox > "$O/gb/xs2.log" 2>&1 || { grep -A8 "error\|undefined" "$O/gb/xs2.log" | head -40; exit 1; }
# the windows (JWM)
export PKG_CONFIG="pkg-config --static"; XL="-lXrender -lXext -lX11 -lxcb -lXau -lXdmcp -lmd -lz -lm"
au libXrender-0.9.10 --disable-malloc0returnsnull
W=$O/gsrc/joewing-jwm-4640d3b; grep -q '"aa.h"' "$W/src/font.c" || patch -d "$W" -p1 -s < "$HERE/jwm.patch"; [ -e "$W/configure" ] || (cd "$W"; touch config.rpath; autoreconf -fi) > "$O/gb/jwm-auto.log" 2>&1 || [ -e "$W/configure" ]
for f in aa.c aa.h; do cmp -s "$HERE/../desk/$f" "$W/src/$f" || { cp "$HERE/../desk/$f" "$W/src/"; rm -f "$O/gb/joewing-jwm-4640d3b.done"; }; done
IN=1 LDFLAGS="-L$G/lib $XL" au joewing-jwm-4640d3b --disable-nls --disable-xft --disable-cairo --disable-rsvg --disable-jpeg --disable-pango --disable-xpm --disable-xinerama --disable-fribidi --enable-xrender --enable-png --enable-shape --x-includes="$G/include" --x-libraries="$G/lib"
done_ libXrender-0.9.10 joewing-jwm-4640d3b
# our own programs, the pictures and the letters
D=$O/desk; rm -rf "$D"; mkdir -p "$D/bin" "$D/xkb" "$D/share"; bb="$O/bin/gui-gcc -O2 -ffunction-sections -Wall -Wextra"
$bb -DTERM_DESK "$HERE/../desk/desk.c" "$HERE/../desk/aa.c" "$HERE/../term.c" -o "$D/bin/desk" -lXrender -lXext -lX11 -lxcb -lXau -lXdmcp; $bb "$HERE/../desk/glass.c" -o "$D/bin/glass"
for a in shell terminal files notes paint calc blocks mines system eyes; do ln "$D/bin/desk" "$D/bin/$a"; done
cp "$O/gb/xs/hw/kdrive/linuxbox/Xlinuxbox" "$G/bin/jwm" "$D/bin/"; gui-strip "$D/bin/desk" "$D/bin/glass" "$D/bin/Xlinuxbox" "$D/bin/jwm"
cp "$HERE/../desk/startx" "$D/bin/"; chmod 755 "$D"/bin/*; cp "$HERE/../desk/jwmrc" "$HERE/../desk/welcome.txt" "$D/share/"
python3 -I "$HERE/../desk/pictures.py" "$D/share" /usr/share/fonts/opentype/inter /usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf "$HERE/../font.h"
printf 'xkb_keymap { xkb_keycodes { include "evdev+aliases(qwerty)" }; xkb_types { include "complete" }; xkb_compat { include "complete" }; xkb_symbols { include "pc+us+inet(evdev)" }; xkb_geometry { include "pc(pc105)" }; };' > "$O/gb/k.xkb"; xkbcomp -w 0 -xkm "$O/gb/k.xkb" "$D/xkb/default.xkm"
# whose it all is: every license, in one file (NOTICE.txt says what's what)
{ for l in xorg-server-21.1.12 libX11-1.8.7 libXext-1.3.4 libXrender-0.9.10 libXfont2-2.0.6 libfontenc-1.1.8 libxkbfile-1.1.0 libxcb-1.15 libXau-1.0.9 libXdmcp-1.1.3 pixman-0.42.2 libmd-1.1.0 libpng-1.6.43 zlib-1.3.dfsg joewing-jwm-4640d3b; do f=; for t in COPYING LICENSE README; do [ -s "$O/gsrc/$l/$t" ] && { f=$O/gsrc/$l/$t; break; }; done; [ "$f" ] || { echo "no license: $l" >&2; exit 1; }; printf '\n======== %s ========\n' "$l"; cat "$f"; done
printf '\n======== the keyboard list: xkeyboard-config ========\n'; cat /usr/share/doc/xkb-data/copyright; printf '\n======== the terminal letters are made from DejaVu Sans Mono ========\n'; cat /usr/share/doc/fonts-dejavu-mono/copyright; printf '\n======== the other letters are made from Inter ========\n'; cat /usr/share/doc/fonts-inter/copyright; } > "$O/gb/lic.txt"
LC_ALL=C sed 's/[^[:print:][:space:]]//g; s/[[:space:]]*$//' "$O/gb/lic.txt" > "$TO/desktop-licenses.txt"
find "$D" -exec touch -h -d @1700000000 {} +
K=$(($(du -sk --apparent-size "$D" | cut -f1) * 21 / 20 / 1024 + 1)); rm -f "$TO/desktop.img"; E2FSPROGS_FAKE_TIME=1700000000 mke2fs -q -t ext2 -b 4096 -m 0 -N 128 -O ^resize_inode -L desk -U 74687230-7762-6163-6b00-000000000003 -E hash_seed=74687230-7762-6163-6b00-000000000004,root_owner=0:0 -d "$D" "$TO/desktop.img" ${K}M
ls -la "$D/bin" "$TO"
