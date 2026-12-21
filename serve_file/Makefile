ARCHS = armv7
TARGET = iphone:clang:latest:4.0

include theos/makefiles/common.mk

TOOL_NAME = serve_file
serve_file_FILES = serve_file.c

clean_all: clean
	rm *.deb *~

include $(THEOS_MAKE_PATH)/tool.mk
