/*
 * Module 8 Exercise, Part 1: compiler_artifacts.c
 *
 * Purpose: Contains constructs that compile very differently at
 * different optimization levels. The student compiles at -O0 through
 * -O3 and compares the disassembly to learn compiler patterns.
 *
 * Constructs:
 *   - Dense switch (jump table) and sparse switch (compare tree)
 *   - Ternary operator vs. if statement (conditional move vs. branch)
 *   - Modulo by constant (magic multiply) vs. by variable (IDIV)
 *   - Small function (inlining candidate)
 *   - Loop with invariant (hoisting at -O1+)
 *   - Struct copy (memcpy call vs. register moves)
 */

#include <stdio.h>
#include <string.h>

/* --- Dense switch: consecutive cases become a jump table, even at -O0 --- */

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

/* --- Sparse switch: a table would be mostly holes, so expect compares --- */

const char *status_text(int code) {
    switch (code) {
    case 200: return "OK";
    case 301: return "Moved Permanently";
    case 404: return "Not Found";
    case 418: return "I'm a teapot";
    case 500: return "Internal Server Error";
    case 503: return "Service Unavailable";
    default:  return "Unhandled";
    }
}

/* --- Ternary vs. if --- */
/*
 * clamp and clamp_if compute the same thing. GCC turns simple ternaries
 * into CMOV even at -O0. The if version branches at -O0 and only becomes
 * CMOV once optimization is on.
 */

int clamp(int value, int lo, int hi) {
    int result = (value < lo) ? lo : value;
    result = (result > hi) ? hi : result;
    return result;
}

int clamp_if(int value, int lo, int hi) {
    if (value < lo) {
        value = lo;
    }
    if (value > hi) {
        value = hi;
    }
    return value;
}

/* --- Modulo --- */
/*
 * Constant divisor: GCC multiplies by a magic constant and shifts at
 * every level, -O0 included. Don't expect an IDIV here.
 */

int classify_by_remainder(int n) {
    int r = n % 7;
    if (r == 0) return 100;
    if (r == 1 || r == 6) return 50;
    if (r == 2 || r == 5) return 25;
    return 10;
}

/*
 * Variable divisor: there's no constant to precompute, so this is a real
 * IDIV at every level.
 */
int remainder_by(int n, int divisor) {
    return n % divisor;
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
        printf("clamp(%d, 0, 100) = %d / %d\n", vals[i],
               clamp(vals[i], 0, 100), clamp_if(vals[i], 0, 100));
    }

    /* Sparse switch */
    int codes[] = {200, 404, 418, 999};
    for (int i = 0; i < 4; i++) {
        printf("Status %d: %s\n", codes[i], status_text(codes[i]));
    }

    /* Modulo */
    for (int n = 0; n < 14; n++) {
        printf("classify(%d) = %d\n", n, classify_by_remainder(n));
    }

    printf("remainder_by(100, 7) = %d\n", remainder_by(100, 7));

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
