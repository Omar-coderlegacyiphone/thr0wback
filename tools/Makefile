ARCHS = armv7
TARGET = iphone:clang:latest:4.0

include theos/makefiles/common.mk

# (0.1.75) the helper (sb.dylib) is built optimized: it draws iOS 3's screen with the main chip, so its speed and the
# battery depend on it (the debug build's -O0 made its own picture code several times slower)
ifeq ($(THEOS_CURRENT_INSTANCE),sb)
DEBUG.CFLAGS = -DDEBUG -O2
endif

TOOL_NAME = decrypt_rootfs check_hfs debug_chunk test_vector verify_rootfs unpack_ios3 try_ios3 ios3_disk ios2_disk ios3_boot pidtest gpuprobe
LIBRARY_NAME = pid1 sb
decrypt_rootfs_FILES = decrypt_rootfs.c
check_hfs_FILES = check_hfs.c
check_hfs_LIBRARIES = z
debug_chunk_FILES = debug_chunk.c
test_vector_FILES = test_vector.c
verify_rootfs_FILES = verify_rootfs.c
unpack_ios3_FILES = unpack_ios3.c
unpack_ios3_LIBRARIES = z
unpack_ios3_CFLAGS = -D_FORTIFY_SOURCE=0
try_ios3_FILES = try_ios3.c
try_ios3_CFLAGS = -D_FORTIFY_SOURCE=0
ios3_disk_FILES = ios3_disk.c
ios3_disk_LIBRARIES = z
ios3_disk_CFLAGS = -D_FORTIFY_SOURCE=0
# (0.1.11) the same tool for iOS 2 on #6
ios2_disk_FILES = ios2_disk.c
ios2_disk_LIBRARIES = z
ios2_disk_CFLAGS = -D_FORTIFY_SOURCE=0
ios3_boot_FILES = ios3_boot.c
# runs on iOS 4.1: the build stops on anything newer (0.1.23 used strnlen, from iOS 4.3)
ios3_boot_CFLAGS = -D_FORTIFY_SOURCE=0 -Werror=unguarded-availability
# (0.1.102) task_for_pid on the iOS 2 programs it starts itself (their memory translator)
ios3_boot_CODESIGN_FLAGS = -Sios3_boot.ent
# runs on iOS 4 (ios3_boot web): its own OpenGL ES once, its messages to the graphics chip written down (0.1.29)
gpuprobe_FILES = gpuprobe.c
gpuprobe_CFLAGS = -D_FORTIFY_SOURCE=0 -Werror=unguarded-availability -Wall -Wextra
# (0.1.167) task_for_pid on iOS 3's SpringBoard (which of its threads redraws)
gpuprobe_CODESIGN_FLAGS = -Sios3_boot.ent
gpuprobe_INSTALL_PATH = /usr/libexec/thr0wback
# these two run in iOS 3 (its dyld and libSystem): nothing newer than libSystem calls
pidtest_FILES = pidtest.c
pidtest_CFLAGS = -D_FORTIFY_SOURCE=0 -fno-stack-protector -Wno-deprecated-declarations -Werror=unguarded-availability
pidtest_INSTALL_PATH = /usr/libexec/thr0wback
pid1_FILES = pid1shim.c
pid1_CFLAGS = -D_FORTIFY_SOURCE=0 -fno-stack-protector -Werror=unguarded-availability
pid1_INSTALL_PATH = /usr/libexec/thr0wback
# this one goes into iOS 3's SpringBoard (0.1.16)
sb_FILES = sbhelper.c
sb_CFLAGS = -D_FORTIFY_SOURCE=0 -fno-stack-protector -Werror=unguarded-availability
sb_FRAMEWORKS = IOKit CoreFoundation
sb_LIBRARIES = objc
sb_INSTALL_PATH = /usr/libexec/thr0wback

clean_all: clean
	rm *.deb *~

include $(THEOS_MAKE_PATH)/tool.mk
include $(THEOS_MAKE_PATH)/library.mk
