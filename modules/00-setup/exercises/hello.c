/*
 * Module 0 Exercise: hello.c
 *
 * Purpose: The simplest possible binary for your first Ghidra session.
 * After compiling this, import it into Ghidra and practice:
 *   - Finding main in the Symbol Tree
 *   - Reading the decompiler output
 *   - Locating the string in Defined Strings
 *   - Following the XREF from the string back to main
 */

#include <stdio.h>

int main(int argc, char *argv[]) {
    printf("Starting analysis journey...\n");

    int count = 0;
    for (int i = 0; i < argc; i++) {
        count += i;
    }

    if (count > 3) {
        printf("Many arguments provided: %d total weight\n", count);
    } else {
        printf("Few arguments: %d total weight\n", count);
    }

    return count;
}
