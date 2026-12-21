ARCHS = armv7
TARGET = iphone:clang:latest:4.0

include theos/makefiles/common.mk

TOOL_NAME = hfs_resize hello_sanity hello_raw
hfs_resize_FILES = main.c
hello_sanity_FILES = hello_sanity.c
hello_raw_FILES = hello_raw.c

clean_all: clean
	rm *.deb *~

include $(THEOS_MAKE_PATH)/tool.mk
