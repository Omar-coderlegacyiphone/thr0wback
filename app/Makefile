export THEOS_DEVICE_IP =
ARCHS = armv7
TARGET = iphone:clang:latest:4.0

include $(THEOS)/makefiles/common.mk

APPLICATION_NAME = Thr0wback
Thr0wback_FILES = Thr0wback.app/main.m Thr0wback.app/AppDelegate.m Thr0wback.app/t0run.c
Thr0wback_FRAMEWORKS = UIKit Foundation CoreGraphics
Thr0wback_RESOURCE_DIRS = Thr0wback.app/Resources
Thr0wback_CFLAGS = -D_FORTIFY_SOURCE=0 -Werror=unguarded-availability

# 1.12: the helper that runs ios3_boot as root (setuid root: set when it's packaged, and again by postinst)
TOOL_NAME = thr0wback-run
thr0wback-run_FILES = helper/thr0wback-run.c
thr0wback-run_INSTALL_PATH = /Applications/Thr0wback.app
thr0wback-run_CFLAGS = -D_FORTIFY_SOURCE=0 -Werror=unguarded-availability

include $(THEOS_MAKE_PATH)/application.mk
include $(THEOS_MAKE_PATH)/tool.mk
