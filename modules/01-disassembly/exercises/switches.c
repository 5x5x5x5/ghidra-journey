/*
 * Module 1 Exercise: switches.c
 *
 * Purpose: Demonstrate how the same C code compiles to dramatically
 * different assembly at different optimization levels. Compile this
 * at -O0, -O1, -O2, -O3 and compare in Ghidra.
 *
 * Things to look for:
 *   - How the switch statement is implemented (jump table? comparisons?)
 *   - At which level main stops calling classify_number and inlines it
 *   - Whether the function still exists afterwards (compare the external
 *     classify_number with the static double_it)
 *   - How the compiler simplifies the arithmetic in score_value
 *   - Basic block count differences in Function Graph view
 */

#include <stdio.h>
#include <stdlib.h>

/*
 * A dense switch: seven consecutive cases. GCC builds a jump table for
 * this even at -O0. Clang -O2 goes further and replaces the whole switch
 * with a lookup into an array of string pointers.
 *
 * Note the default case. C's % keeps the sign of the dividend, so a
 * negative n that isn't a multiple of 7 gives a remainder of -1 to -6
 * and lands there.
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
        return "negative remainder";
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
 * A small helper that gets inlined as soon as optimization is on.
 * Because it is static, no other file can call it, so once it has been
 * inlined the compiler drops the standalone copy entirely.
 */
static int double_it(int v) {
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
