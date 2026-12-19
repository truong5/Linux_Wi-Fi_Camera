# Toolchain
CROSS_COMPILE ?= aarch64-linux-gnu-

CC      := $(CROSS_COMPILE)gcc
STRIP   := $(CROSS_COMPILE)strip

# Compiler flags
CFLAGS := \
	-O2 \
	-Wall \
	-std=gnu99
# 	-I ../generic_command/include 

# Linker flags
LDFLAGS := \
	-Wl,-gc-sections \

SRC := dhcp_client.c

dhcp_client: $(SRC)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ -lpthread -lm -lrt -ldl
	$(STRIP) --strip-unneeded $@

clean:
	rm -rf dhcp_client
