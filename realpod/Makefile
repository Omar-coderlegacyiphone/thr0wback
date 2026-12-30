ARCHS = armv7
TARGET = iphone:clang:latest:4.0

include theos/makefiles/common.mk

# (optimized: it does the iPod's work with the main chip; no libgcc_s: div.c)
DEBUG.CFLAGS = -DDEBUG -O2
TOOL_NAME = realpod
realpod_FILES = main.c ipod.c arm7.c disk.c direct.c fast.c look.c div.c snd.c
realpod_CFLAGS = -O2 -D_FORTIFY_SOURCE=0 -Werror=unguarded-availability -Wall -Wextra -Wno-unused-function
realpod_INSTALL_PATH = /usr/libexec/thr0wback

include $(THEOS_MAKE_PATH)/tool.mk
