#!/bin/sh
# Shared.app for iOS 3.0 to 3.1.3: the old file format (as ios2glue/build.sh's), every name looked up in all libraries
# (-flat_namespace: iOS 3 has some classes in other libraries than the SDK says). Its program ends up in Shared.app/Shared
set -e
cd "$(dirname "$0")"
T=/home/ubuntu/theos/toolchain/linux/iphone/bin
SDK=/home/ubuntu/theos/sdks/iPhoneOS16.5.sdk
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
$T/clang -target armv7-apple-ios3.0 -c ../tools/ios2glue/crt6.s -o $W/crt6.o
$T/clang -target armv7-apple-ios3.0 -isysroot $SDK -Os -Wall -Wextra -Wno-deprecated-declarations -Werror=unguarded-availability -fno-objc-arc \
	-fno-stack-protector -D_FORTIFY_SOURCE=0 -c main.m -o $W/main.o
$T/ld -arch armv7 -ios_version_min 3.0 -syslibroot $SDK -execute -flat_namespace -e start -o $W/Shared $W/crt6.o $W/main.o \
	-framework UIKit -framework Foundation -framework CoreFoundation -framework CoreGraphics -framework AVFoundation -lobjc -lSystem 2>&1 | grep -v 'is deprecated' || true
$T/ldid -S $W/Shared
install -m755 $W/Shared Shared.app/Shared
ls -l Shared.app
