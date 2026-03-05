CC = gcc
CFLAGS = -O0 -Wall

# The crackme is stripped to remove symbols, making it a
# realistic target for the anti-RE analysis exercise.

all: crackme

crackme: crackme.c
	$(CC) $(CFLAGS) -o $@ $< && strip $@

clean:
	rm -f crackme

.PHONY: all clean
