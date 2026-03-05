CC = gcc
CFLAGS = -O0 -Wall

# Build with no optimizations so the disassembly closely mirrors the source.
# This makes it easier to connect C constructs to their assembly equivalents.

all: hello

hello: hello.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f hello

.PHONY: all clean
