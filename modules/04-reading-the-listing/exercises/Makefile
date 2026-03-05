CC = gcc
CFLAGS_COMMON = -Wall

# Two builds of the same source:
#   asm_patterns_debug — compiled with -g (DWARF debug info)
#   asm_patterns       — compiled without debug info
#
# Comparing them in Ghidra shows the difference debug symbols make:
# variable names, types, source line mappings.

all: asm_patterns_debug asm_patterns

asm_patterns_debug: asm_patterns.c
	$(CC) $(CFLAGS_COMMON) -O0 -g -o $@ $<

asm_patterns: asm_patterns.c
	$(CC) $(CFLAGS_COMMON) -O0 -o $@ $<

clean:
	rm -f asm_patterns_debug asm_patterns

.PHONY: all clean
