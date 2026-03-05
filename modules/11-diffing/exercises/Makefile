CC = gcc
CFLAGS = -O0 -Wall

# Two versions of the same tool — stripped, so the student must
# use Program Diff and FCP to find the differences.

all: cipher_v1 cipher_v2

cipher_v1: cipher_v1.c
	$(CC) $(CFLAGS) -o $@ $< && strip $@

cipher_v2: cipher_v2.c
	$(CC) $(CFLAGS) -o $@ $< && strip $@

clean:
	rm -f cipher_v1 cipher_v2

.PHONY: all clean
