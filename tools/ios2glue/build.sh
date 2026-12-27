#!/bin/sh
# (0.1.93) the helpers for iOS 2: armv6, the old file format iOS 2's dyld reads (no compressed binding info: built
# for iOS 3.0, the last before it), with ios2glue's start and lazy binder in place of crt1.o and dylib1.o.
# -ffixed-r9 (0.1.95): iOS 2 keeps each thread's pointer in r9 (iOS 3 moved it), so our code must never touch r9.
# -DIOS2: the SpringBoard helper tells iOS 2 it's on an iPhone 3G (N82AP, iPhone1,2), the phone iOS 2.2.1 is for.
set -e
cd "$(dirname "$0")/.."
T=/home/ubuntu/theos/toolchain/linux/iphone/bin
SDK=/home/ubuntu/theos/sdks/iPhoneOS16.5.sdk
O=.theos/obj/ios2
mkdir -p $O
CF="-target armv6-apple-ios3.0 -ffixed-r9 -isysroot $SDK -D_FORTIFY_SOURCE=0 -fno-stack-protector -O2 -DIOS2=1 -Wno-deprecated-declarations -Werror=unguarded-availability"
$T/clang -target armv6-apple-ios3.0 -c ios2glue/dylib6.s -o $O/dylib6.o
$T/clang -target armv6-apple-ios3.0 -c ios2glue/crt6.s -o $O/crt6.o
$T/clang $CF -c pid1shim.c -o $O/pid1shim.o
$T/clang $CF -c pidtest.c -o $O/pidtest.o
$T/clang $CF -c sbhelper.c -o $O/sbhelper.o
L="$T/ld -arch armv6 -ios_version_min 3.0 -syslibroot $SDK"
$L -dylib -install_name /usr/lib/thr0wback-pid1.dylib -o $O/pid1.dylib $O/pid1shim.o $O/dylib6.o -lSystem 2>&1 | grep -v 'is deprecated' || true
$L -dylib -install_name /usr/lib/thr0wback-sb.dylib -o $O/sb.dylib $O/sbhelper.o $O/dylib6.o -lSystem -lobjc -framework IOKit -framework CoreFoundation 2>&1 | grep -v 'is deprecated' || true
$L -execute -e start -o $O/pidtest $O/crt6.o $O/pidtest.o -lSystem 2>&1 | grep -v 'is deprecated' || true
# (0.1.154) iOS 3.0's and 3.0.1's: iOS 3's helpers (armv7) in the old file format too: their dyld can't read 3.1's new one
O3=.theos/obj/ios30
mkdir -p $O3
C3="-target armv7-apple-ios3.0 -isysroot $SDK -D_FORTIFY_SOURCE=0 -fno-stack-protector -O2 -Wno-deprecated-declarations -Werror=unguarded-availability"
for f in dylib6 crt6; do $T/clang -target armv7-apple-ios3.0 -c ios2glue/$f.s -o $O3/$f.o; done
for f in pid1shim pidtest sbhelper; do $T/clang $C3 -c $f.c -o $O3/$f.o; done
L3="$T/ld -arch armv7 -ios_version_min 3.0 -syslibroot $SDK"
$L3 -dylib -install_name /usr/lib/thr0wback-pid1.dylib -o $O3/pid1.dylib $O3/pid1shim.o $O3/dylib6.o -lSystem 2>&1 | grep -v 'is deprecated' || true
$L3 -dylib -install_name /usr/lib/thr0wback-sb.dylib -o $O3/sb.dylib $O3/sbhelper.o $O3/dylib6.o -lSystem -lobjc -framework IOKit -framework CoreFoundation 2>&1 | grep -v 'is deprecated' || true
$L3 -execute -e start -o $O3/pidtest $O3/crt6.o $O3/pidtest.o -lSystem 2>&1 | grep -v 'is deprecated' || true
for f in pid1.dylib pidtest sb.dylib; do $T/ldid -S $O3/$f; done
# (0.1.141) iOS 1.0's: the helper and the test; (0.1.146) sb1.c, a drawing helper of its own (its libobjc is too old for sbhelper.c)
O1=.theos/obj/ios1
mkdir -p $O1
$T/clang -target armv6-apple-ios3.0 -c ios2glue/sys1.s -o $O1/sys1.o
$T/clang $CF -DIOS1=1 -c pid1shim.c -o $O1/pid1shim.o
$T/clang $CF -DIOS1=1 -c pidtest.c -o $O1/pidtest.o
$L -dylib -install_name /usr/lib/thr0wback-pid1.dylib -o $O1/pid1.dylib $O1/pid1shim.o $O1/sys1.o $O/dylib6.o -lSystem 2>&1 | grep -v 'is deprecated' || true
$L -execute -e start -o $O1/pidtest $O/crt6.o $O1/pidtest.o -lSystem 2>&1 | grep -v 'is deprecated' || true
$T/clang -target armv6-apple-ios3.0 -c ios2glue/hook1.s -o $O1/hook1.o
$T/clang $CF -DIOS1=1 -Wall -Wextra -c sb1.c -o $O1/sb1.o
$L -dylib -install_name /usr/lib/thr0wback-sb.dylib -o $O1/sb.dylib $O1/sb1.o $O1/hook1.o $O1/sys1.o $O/dylib6.o -lSystem 2>&1 | grep -v 'is deprecated' || true
for f in pid1.dylib pidtest sb.dylib; do $T/ldid -S $O1/$f; done
for f in pid1.dylib sb.dylib pidtest; do $T/ldid -S $O/$f; done
ls -l $O/pid1.dylib $O/sb.dylib $O/pidtest
# (0.1.95) no r9 anywhere in them (it's iOS 2's thread pointer). (0.1.152: from the compiler's own assembly, not otool's
# reading of the finished file, which takes numbers and texts between the code for code)
n=0
r9() { # r9 <file> <words for the compiler>
	f=$1; shift
	$T/clang $CF "$@" -S $f -o $O/r9.s
	grep -q 'bx.*lr\|pop' $O/r9.s || { echo "$f: no code to check"; exit 1; }
	c=$(grep -E '^[[:space:]]+[a-z]' $O/r9.s | grep -vE '^[[:space:]]+\.' | grep -E '[[:space:],{-](r9|sb)([],}[:space:]!-]|$)' | grep -cvE 'mov[[:space:]]+r[0-9]+, r9$' || true) # (only reading it, pidtest: fine)
	[ "$c" = 0 ] || { echo "$f uses r9 ($c times)"; exit 1; }
}
r9 pid1shim.c; r9 pidtest.c; r9 sbhelper.c; r9 pid1shim.c -DIOS1=1; r9 pidtest.c -DIOS1=1; r9 sb1.c -DIOS1=1
grep -nE '[[:space:],{-](r9|sb)([],}[:space:]!-]|$)' ios2glue/*.s | grep -v '@.*r9' && { echo "a .s file uses r9"; exit 1; }
rm -f $O/r9.s
echo "no r9: ok"
