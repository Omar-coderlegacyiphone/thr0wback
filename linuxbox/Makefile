ARCHS = armv7
TARGET = iphone:clang:latest:4.0

include theos/makefiles/common.mk

# (optimized: it does the pretend computer's work with the main chip; no libgcc_s: div.c)
DEBUG.CFLAGS = -DDEBUG -O2
TOOL_NAME = linuxbox
linuxbox_FILES = main.c cpu.c dev.c term.c kbd.c gui.c ../realpod/snd.c ../realpod/div.c
linuxbox_CFLAGS = -O2 -D_FORTIFY_SOURCE=0 -Werror=unguarded-availability -Wall -Wextra -Wno-unused-function
linuxbox_INSTALL_PATH = /usr/libexec/thr0wback

include $(THEOS_MAKE_PATH)/tool.mk
