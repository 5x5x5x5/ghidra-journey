CC = gcc
CFLAGS = -O0 -Wall

# Single build — the focus is on navigating the binary in Ghidra,
# not comparing compilation variants.

all: call_chain

call_chain: call_chain.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f call_chain

.PHONY: all clean
