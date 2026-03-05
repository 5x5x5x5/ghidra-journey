/*
 * Module 1 Exercise: switches.c
 *
 * Purpose: Demonstrate how the same C code compiles to dramatically
 * different assembly at different optimization levels. Compile this
 * at -O0, -O1, -O2, -O3 and compare in Ghidra.
 *
 * Things to look for:
 *   - How the switch statement is implemented (jump table? comparisons?)
 *   - Whether classify_number gets inlined into main at higher -O levels
 *   - How the compiler simplifies the arithmetic in score_value
 *   - Basic block count differences in Function Graph view
 */

#include <stdio.h>
#include <stdlib.h>

/*
 * A switch with enough cases to potentially generate a jump table.
 * At -O0, expect a series of comparisons or a jump table.
 * At -O2+, the compiler may restructure this significantly.
 */
const char *classify_number(int n) {
    switch (n % 7) {
    case 0:
        return "divisible by seven";
    case 1:
        return "one past a multiple";
    case 2:
        return "two past";
    case 3:
        return "midpoint remainder";
    case 4:
        return "four past";
    case 5:
        return "almost there";
    case 6:
        return "one short";
    default:
        return "unreachable";
    }
}

/*
 * Mixed arithmetic and branching. Compilers love to simplify this.
 * At -O0: straightforward step-by-step computation.
 * At -O2+: the compiler may fold constants, eliminate branches it
 * can prove are always/never taken, or restructure entirely.
 */
int score_value(int x, int y) {
    int result = 0;

    if (x > 0 && y > 0) {
        result = x * y;
    } else if (x > 0) {
        result = x * 2;
    } else if (y > 0) {
        result = y * 3;
    } else {
        result = -1;
    }

    /* The compiler might turn this loop into a closed-form expression */
    for (int i = 0; i < 4; i++) {
        result += i * x;
    }

    return result;
}

/*
 * A small helper to see if it gets inlined at higher optimization.
 * Single-line return functions are prime inlining candidates.
 */
int double_it(int v) {
    return v * 2;
}

int main(int argc, char *argv[]) {
    int input = 42;
    if (argc > 1) {
        input = atoi(argv[1]);
    }

    const char *category = classify_number(input);
    printf("Number %d is: %s\n", input, category);

    int score = score_value(input, input - 10);
    printf("Score: %d\n", score);

    int doubled = double_it(score);
    printf("Doubled: %d\n", doubled);

    return 0;
}
