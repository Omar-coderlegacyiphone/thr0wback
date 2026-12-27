#!/bin/sh
# TubeBack's .deb: armv7 (iPhone 4, 3GS) and armv6 (iPhone 3G), for iOS 4. usage: sh build.sh <folder for the .deb>
set -e
cd "$(dirname "$0")"
T=/home/ubuntu/theos/toolchain/linux/iphone/bin
SDK=/home/ubuntu/theos/sdks/iPhoneOS16.5.sdk
OUT=${1:-.}; W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
for a in armv6 armv7; do
	$T/clang -target $a-apple-ios4.0 -isysroot $SDK -O2 -Wall -Wextra -Wno-deprecated-declarations -Werror=unguarded-availability -fno-objc-arc -fno-stack-protector -D_FORTIFY_SOURCE=0 -c TubeBack.m -o $W/$a.o
	$T/ld -arch $a -ios_version_min 4.0 -syslibroot $SDK -dylib -install_name /Library/MobileSubstrate/DynamicLibraries/TubeBack.dylib -o $W/$a.dylib $W/$a.o -framework Foundation -framework UIKit -framework CoreFoundation -lobjc -lSystem 2>&1 | grep -v 'is deprecated' || true
	$T/ldid -S $W/$a.dylib
done
mkdir $W/p; cp -R layout/. $W/p/
$T/lipo -create $W/armv6.dylib $W/armv7.dylib -output $W/p/Library/MobileSubstrate/DynamicLibraries/TubeBack.dylib
find $W/p -type d -exec chmod 755 {} +; find $W/p -type f -exec chmod 644 {} +
chmod 755 $W/p/Library/MobileSubstrate/DynamicLibraries/TubeBack.dylib
V=$(sed -n 's/^Version: //p' layout/DEBIAN/control)
dpkg-deb -Zgzip --root-owner-group -b $W/p "$OUT/com.thr0wback.tubeback_${V}_iphoneos-arm.deb"
