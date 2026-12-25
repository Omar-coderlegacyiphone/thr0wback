ARCHS = armv7
TARGET = iphone:clang:latest:4.0
include theos/makefiles/common.mk
TOOL_NAME = tlsroots
tlsroots_FILES = tlsroots.c
tlsroots_CFLAGS = -Wall -Wextra -D_FORTIFY_SOURCE=0 -Werror=unguarded-availability -Wno-deprecated-declarations
tlsroots_FRAMEWORKS = CoreFoundation Security
tlsroots_CODESIGN_FLAGS = -Stlsroots.ent
include $(THEOS_MAKE_PATH)/tool.mk
