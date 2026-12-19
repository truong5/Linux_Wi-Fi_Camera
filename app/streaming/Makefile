# Toolchain
CROSS_COMPILE ?= aarch64-linux-gnu-

CC      := $(CROSS_COMPILE)gcc
STRIP   := $(CROSS_COMPILE)strip

all: streaming.c
	$(CC) -o streaming streaming.c video.c -lpthread -lrt

clean:
	rm -rf streaming