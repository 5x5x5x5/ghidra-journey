CC = gcc
# -O1 is closer to real code than -O0. -fno-inline keeps each algorithm in a
# function of its own, so you can study one shape at a time.
CFLAGS = -std=c11 -Wall -Wextra -O1 -fno-inline

all: algo_box

algo_box: algo_box.c
	$(CC) $(CFLAGS) -s -o $@ $<

clean:
	rm -f algo_box

.PHONY: all clean
