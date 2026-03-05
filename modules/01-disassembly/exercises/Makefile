CC = gcc
CFLAGS_COMMON = -Wall

# Build the same source at four optimization levels.
# Import all four into Ghidra and compare.

all: switches_O0 switches_O1 switches_O2 switches_O3

switches_O0: switches.c
	$(CC) $(CFLAGS_COMMON) -O0 -o $@ $<

switches_O1: switches.c
	$(CC) $(CFLAGS_COMMON) -O1 -o $@ $<

switches_O2: switches.c
	$(CC) $(CFLAGS_COMMON) -O2 -o $@ $<

switches_O3: switches.c
	$(CC) $(CFLAGS_COMMON) -O3 -o $@ $<

clean:
	rm -f switches_O0 switches_O1 switches_O2 switches_O3

.PHONY: all clean
