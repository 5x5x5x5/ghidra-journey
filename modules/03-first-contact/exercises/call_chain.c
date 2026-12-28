/*
 * Module 3 Exercise: call_chain.c
 *
 * Purpose: A program with a clear pipeline of function calls for
 * practicing Ghidra navigation. Each function does something
 * distinct so the decompiler output is recognizable.
 *
 * main calls each stage in order (the stages don't call each other):
 *   validate_input, parse_data, transform, output_result, cleanup
 *
 * Design goals for the exercise:
 *   - Each function has a different "shape" (string ops, arithmetic,
 *     loops, conditionals) so students can distinguish them in the
 *     disassembly and decompiler
 *   - Embedded strings give landmarks for XREF practice
 *   - Global state gives Symbol Tree entries to find
 *   - Small enough to fully explore in one sitting
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_LEN 64
#define MAGIC_MULTIPLIER 7
#define BANNER "=== Data Pipeline v1.0 ==="

/* Global counters — visible in the Symbol Tree */
int g_records_processed = 0;
int g_errors_encountered = 0;

/*
 * cleanup: releases resources and prints a summary.
 * Called last in the chain.
 */
void cleanup(char *buf) {
    if (buf != NULL) {
        free(buf);
    }
    printf("Cleanup complete. Processed: %d, Errors: %d\n",
           g_records_processed, g_errors_encountered);
}

/*
 * output_result: formats and prints the transformed value.
 * Contains a conditional branch on the sign of the result.
 */
void output_result(int value, const char *label) {
    if (value < 0) {
        printf("WARNING: negative result for '%s': %d\n", label, value);
        g_errors_encountered++;
    } else if (value == 0) {
        printf("NOTICE: zero result for '%s'\n", label);
    } else {
        printf("OK: '%s' => %d\n", label, value);
    }
    g_records_processed++;
}

/*
 * transform: applies arithmetic transformations in a loop.
 * The loop and accumulator pattern is common in real code.
 */
int transform(const int *values, int count) {
    int accumulator = 0;
    for (int i = 0; i < count; i++) {
        int v = values[i];
        if (v % 2 == 0) {
            accumulator += v * MAGIC_MULTIPLIER;
        } else {
            accumulator -= v;
        }
    }
    return accumulator;
}

/*
 * parse_data: converts a comma-separated string of integers
 * into an array. Returns the count of parsed values.
 * Demonstrates string scanning and array filling.
 */
int parse_data(const char *input, int *out, int max_out) {
    int count = 0;
    const char *p = input;

    while (*p != '\0' && count < max_out) {
        /* skip whitespace */
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (*p == '\0') {
            break;
        }

        char *end;
        long val = strtol(p, &end, 10);
        if (end == p) {
            /* not a number — skip to next comma or end */
            fprintf(stderr, "Parse error near: '%.10s'\n", p);
            g_errors_encountered++;
            while (*end != ',' && *end != '\0') {
                end++;
            }
        } else {
            out[count++] = (int)val;
        }

        p = end;
        if (*p == ',') {
            p++;
        }
    }
    return count;
}

/*
 * validate_input: checks that the input string is non-empty
 * and contains only allowed characters (digits, commas, spaces,
 * minus signs). Returns 1 if valid, 0 if not.
 */
int validate_input(const char *input) {
    if (input == NULL || input[0] == '\0') {
        fprintf(stderr, "Validation failed: empty input\n");
        return 0;
    }

    size_t len = strlen(input);
    if (len > MAX_LEN) {
        fprintf(stderr, "Validation failed: input too long (%zu > %d)\n",
                len, MAX_LEN);
        return 0;
    }

    for (size_t i = 0; i < len; i++) {
        char c = input[i];
        if (!isdigit((unsigned char)c) && c != ',' && c != ' ' && c != '-' && c != '\t') {
            fprintf(stderr, "Validation failed: illegal character '%c' at position %zu\n",
                    c, i);
            return 0;
        }
    }
    return 1;
}

int main(int argc, char *argv[]) {
    printf("%s\n", BANNER);

    if (argc < 2) {
        fprintf(stderr, "Usage: %s \"num1,num2,num3,...\"\n", argv[0]);
        fprintf(stderr, "Example: %s \"10, 3, -5, 8, 21\"\n", argv[0]);
        return 1;
    }

    const char *raw_input = argv[1];

    if (!validate_input(raw_input)) {
        return 2;
    }

    int values[MAX_LEN];
    int count = parse_data(raw_input, values, MAX_LEN);

    if (count == 0) {
        fprintf(stderr, "No values parsed from input\n");
        return 3;
    }

    printf("Parsed %d value(s)\n", count);

    int result = transform(values, count);

    /* Allocate a label string to give cleanup() something to free */
    char *label = malloc(strlen(raw_input) + 1);
    if (label != NULL) {
        strcpy(label, raw_input);
    }

    output_result(result, label != NULL ? label : "unknown");
    cleanup(label);

    return 0;
}
