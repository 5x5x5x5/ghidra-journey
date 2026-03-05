CC = gcc
CFLAGS_COMMON = -Wall

# Four optimization levels of the same source.
# Loading all four into Ghidra reveals how the compiler transforms
# each construct differently at each level.

all: artifacts_O0 artifacts_O1 artifacts_O2 artifacts_O3

artifacts_O0: compiler_artifacts.c
	$(CC) $(CFLAGS_COMMON) -O0 -o $@ $<

artifacts_O1: compiler_artifacts.c
	$(CC) $(CFLAGS_COMMON) -O1 -o $@ $<

artifacts_O2: compiler_artifacts.c
	$(CC) $(CFLAGS_COMMON) -O2 -o $@ $<

artifacts_O3: compiler_artifacts.c
	$(CC) $(CFLAGS_COMMON) -O3 -o $@ $<

clean:
	rm -f artifacts_O0 artifacts_O1 artifacts_O2 artifacts_O3

.PHONY: all clean
