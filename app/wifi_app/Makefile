# Toolchain
CC      ?= gcc
STRIP   ?= strip

# Paths
HEADER_SERIAL_API_DIR := ../generic_command/include
GENERIC_LIB_DIR       := ../generic_command/lib
SDK_INC_DIR := ../include

# Include directories
INCLUDES := \
	-I$(SDK_INC_DIR) \
	-I$(HEADER_SERIAL_API_DIR) \

# Compiler flags
CFLAGS := \
	$(INCLUDES) \
	-O2 \
	-Wall \
	-Wno-unused-variable

# Linker flags
LDFLAGS += \
	-Wl,-gc-sections \
	-Wl,-rpath,'$$ORIGIN/../generic_command/lib'

# Libraries
LIBS := \
	-L$(GENERIC_LIB_DIR) \
	-lgeneric_command \
	-lpthread \
	-lm \
	-lrt \
	-ldl

# Default target
TARGET := wifi_scan wifi_connect
all: $(TARGET)

# Scan target
wifi_scan: wifi_scan.c $(wildcard ../generic_command_demo_wifi/src/*.c)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LIBS)
	$(STRIP) --strip-unneeded $@

# Connect target
wifi_connect: wifi_connect.c $(wildcard ../generic_command_demo_wifi/src/*.c)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LIBS)
	$(STRIP) --strip-unneeded $@

# Disconnect target
#wifi_disconnect: wifi_disconnect.c $(wildcard ../generic_command_demo_wifi/src/*.c)
#	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LIBS)
#	$(STRIP) --strip-unneeded $@

# Get wifi info target
#get_wifi_info: get_wifi_info.c $(wildcard ../generic_command_demo_wifi/src/*.c)
#	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LIBS)
#	$(STRIP) --strip-unneeded $@

# Clean
clean:
	rm -rf $(TARGET)
