ARCHS = armv7
TARGET = iphone:clang:latest:4.0

include theos/makefiles/common.mk

# (optimized: it draws with the main chip; and no libgcc_s, as gpuprobe)
DEBUG.CFLAGS = -DDEBUG -O2
TOOL_NAME = podos
podos_FILES = podos.c
podos_CFLAGS = -O2 -D_FORTIFY_SOURCE=0 -Werror=unguarded-availability -Wall -Wextra

include $(THEOS_MAKE_PATH)/tool.mk
