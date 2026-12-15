TARGET = SystemButtonRemapper
OBJS = system_button_remapper.o remap.o

BUILD_PRX = 1
PRX_EXPORTS = exports.exp
USE_KERNEL_LIBS = 1
PSP_FW_VERSION = 660
CFLAGS = -O2 -G0 -Wall -Wextra -Werror
LIBS = -lpspsystemctrl_kernel

PSPSDK := $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
