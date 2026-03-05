CC = gcc
CFLAGS = -O0 -Wall

# Stripped build only — the exercise is about improving decompiler
# output through annotation, not comparing symbol availability.

all: crypto_tool

crypto_tool: crypto_tool.c
	$(CC) $(CFLAGS) -o $@ $< && strip $@

clean:
	rm -f crypto_tool

.PHONY: all clean
