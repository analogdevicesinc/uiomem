#*
# * Copyright (c) 2022, Analog Devices, Inc. <www.analog.com>
# * All rights reserved.
# *
# *

C_SRC := uiomem.c 
CFLAGS := -pthread -g -O0 -Werror -Wall -lm  -I. -MD
#CFLAGS +=-I/mnt/c/Adi.Tpg.Tools/ApiToolchains/gcc-linaro-7.4.1-2019.02-i686-mingw32_aarch64-linux-gnu/aarch64-linux-gnu/libc/usr/include

CROSS_COMPILE := aarch64-linux-gnu-
CC := $(CROSS_COMPILE)gcc
NM := $(CROSS_COMPILE)nm

ifeq ($(or $(COMSPEC),$(ComSpec)),)
RM := rm -rf
else
RM := cs-rm -rf
endif

ELF ?= $(basename $(firstword $(C_SRC)))
OBJ := $(patsubst %.c,%.o,$(C_SRC))

.PHONY: all
all:  $(ELF) 

	
.PHONY:
clean:
	$(RM) $(ELF) $(OBJ) *.objdump *.map *.d

$(OBJ): %.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

$(ELF): $(OBJ)  
	$(CC) $(CFLAGS) $(OBJ) -o $@ $(LDFLAGS)
	$(NM) $@ > $@.map

