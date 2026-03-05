CC = gcc
CFLAGS = -O0 -Wall

# Single build — the exercise focuses on applying type information
# in Ghidra, not comparing compilation variants.

all: network_structs

network_structs: network_structs.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f network_structs

.PHONY: all clean
