/*
 * Module 8 Exercise, Part 1: compiler_artifacts.c
 *
 * Purpose: Contains constructs that compile very differently at
 * different optimization levels. The student compiles at -O0 through
 * -O3 and compares the disassembly to learn compiler patterns.
 *
 * Constructs:
 *   - switch statement (jump table vs. if-else chain vs. binary search)
 *   - Ternary operator (conditional move vs. branch)
 *   - Modulo by constant (magic multiplication trick at -O1+)
 *   - Small function (inlining candidate)
 *   - Loop with invariant (hoisting at -O1+)
 *   - Struct copy (memcpy call vs. register moves)
 */

#include <stdio.h>
#include <string.h>

/* --- Switch statement (jump table behavior varies by -O level) --- */

const char *day_name(int day) {
    switch (day) {
    case 0: return "Sunday";
    case 1: return "Monday";
    case 2: return "Tuesday";
    case 3: return "Wednesday";
    case 4: return "Thursday";
    case 5: return "Friday";
    case 6: return "Saturday";
    default: return "Unknown";
    }
}

/* --- Ternary operator (conditional move pattern) --- */

int clamp(int value, int lo, int hi) {
    int result = (value < lo) ? lo : value;
    result = (result > hi) ? hi : result;
    return result;
}

/* --- Modulo by constant --- */
/*
 * At -O0: uses DIV/IDIV instruction
 * At -O1+: compiler replaces with multiplication by magic constant
 *           followed by shift — much faster, very confusing to read
 */

int classify_by_remainder(int n) {
    int r = n % 7;
    if (r == 0) return 100;
    if (r == 1 || r == 6) return 50;
    if (r == 2 || r == 5) return 25;
    return 10;
}

/* --- Small inlining candidate --- */

static int square(int x) {
    return x * x;
}

int sum_of_squares(int a, int b, int c) {
    return square(a) + square(b) + square(c);
}

/* --- Loop with invariant expression --- */
/*
 * At -O0: multiplier * base is computed every iteration
 * At -O1+: compiler hoists multiplier * base out of the loop
 */

int accumulate_scaled(const int *arr, int count, int multiplier, int base) {
    int total = 0;
    for (int i = 0; i < count; i++) {
        total += arr[i] * (multiplier * base);
    }
    return total;
}

/* --- Struct copy patterns --- */

struct Config {
    int width;
    int height;
    int depth;
    char label[20];
};

struct Config make_default_config(void) {
    struct Config c;
    c.width = 1920;
    c.height = 1080;
    c.depth = 32;
    strncpy(c.label, "default-profile", sizeof(c.label) - 1);
    c.label[sizeof(c.label) - 1] = '\0';
    return c;
}

void apply_config(struct Config cfg) {
    printf("Config: %dx%dx%d [%s]\n", cfg.width, cfg.height, cfg.depth, cfg.label);
}

/* --- main --- */

int main(void) {
    /* Switch */
    for (int d = 0; d <= 7; d++) {
        printf("Day %d: %s\n", d, day_name(d));
    }

    /* Ternary / clamp */
    int vals[] = {-5, 0, 50, 100, 150};
    for (int i = 0; i < 5; i++) {
        printf("clamp(%d, 0, 100) = %d\n", vals[i], clamp(vals[i], 0, 100));
    }

    /* Modulo */
    for (int n = 0; n < 14; n++) {
        printf("classify(%d) = %d\n", n, classify_by_remainder(n));
    }

    /* Inlining */
    printf("sum_of_squares(3,4,5) = %d\n", sum_of_squares(3, 4, 5));

    /* Loop invariant */
    int data[] = {1, 2, 3, 4, 5};
    printf("accumulate_scaled = %d\n", accumulate_scaled(data, 5, 3, 10));

    /* Struct copy */
    struct Config cfg = make_default_config();
    apply_config(cfg);

    return 0;
}
