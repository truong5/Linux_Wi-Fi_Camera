# Toolchain
CC      ?= gcc
STRIP   ?= strip

# Include directories
INCLUDES := \
	-I../include \
	-I./include \
	-I./src/include

# Compiler flags
CFLAGS := \
	$(INCLUDES) \
	-O2 \
	-Wall \
	-fPIC \
	-std=gnu99

# Linker flags
LDFLAGS += \
	-shared \
	-Wl,-gc-sections

# Libraries
LIBS := \
	-lpthread \
	-lm \
	-lrt \
	-ldl

# Source files
SRCS := \
	$(wildcard ./src/*.c) \
	$(wildcard ./src/port/linux/*.c)

# Build shared library directly from .c files
libgeneric_command.so: $(SRCS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LIBS)
	$(STRIP) --strip-unneeded $@
	@mkdir -p ./lib
	@mv $@ ./lib/

clean:
	rm -rf ./lib
	rm -f libgeneric_command.so