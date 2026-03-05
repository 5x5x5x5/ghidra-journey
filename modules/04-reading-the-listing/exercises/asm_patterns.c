/*
 * Module 4 Exercise: asm_patterns.c
 *
 * Purpose: Demonstrate common C constructs and how they compile
 * to x86-64 assembly. Each function isolates a specific pattern
 * so students can match disassembly back to source.
 *
 * Patterns covered:
 *   1. if/else branching        → CMP + conditional jump
 *   2. for loop with array      → counter, base + index*scale
 *   3. while loop with pointers → pointer increment, dereference
 *   4. nested conditions (&&/||)→ short-circuit evaluation
 *   5. many parameters (7+)     → some go on stack (System V AMD64)
 *   6. struct return by value   → hidden pointer parameter
 */

#include <stdio.h>
#include <string.h>

/* --- 1. if/else branching --- */

const char *classify_temp(int celsius) {
    if (celsius < 0) {
        return "freezing";
    } else if (celsius < 20) {
        return "cold";
    } else if (celsius < 35) {
        return "warm";
    } else {
        return "hot";
    }
}

/* --- 2. for loop with array access --- */

int sum_above_threshold(const int *arr, int count, int threshold) {
    int total = 0;
    for (int i = 0; i < count; i++) {
        if (arr[i] > threshold) {
            total += arr[i];
        }
    }
    return total;
}

/* --- 3. while loop with pointer arithmetic --- */

int count_char(const char *str, char target) {
    int count = 0;
    const char *p = str;
    while (*p != '\0') {
        if (*p == target) {
            count++;
        }
        p++;
    }
    return count;
}

/* --- 4. nested conditions with && and || --- */

int is_valid_coordinate(int x, int y, int max_x, int max_y) {
    if ((x >= 0 && x < max_x) && (y >= 0 && y < max_y)) {
        return 1;
    }
    if (x == -1 || y == -1) {
        return -1;  /* sentinel value */
    }
    return 0;
}

/* --- 5. Function with 7+ parameters (forces stack passing) --- */

/*
 * System V AMD64 ABI passes the first 6 integer args in registers:
 *   RDI, RSI, RDX, RCX, R8, R9
 * The 7th and beyond go on the stack. This function has 8 parameters
 * so you can observe the transition in the disassembly.
 */
long compute_weighted(int a, int b, int c, int d,
                      int e, int f, int g, int h) {
    long result = 0;
    result += (long)a * 1;
    result += (long)b * 2;
    result += (long)c * 3;
    result += (long)d * 4;
    result += (long)e * 5;
    result += (long)f * 6;
    result += (long)g * 7;   /* 7th param — from stack */
    result += (long)h * 8;   /* 8th param — from stack */
    return result;
}

/* --- 6. Struct returned by value --- */

/*
 * When a function returns a struct by value, the compiler typically
 * passes a hidden pointer as the first argument (the caller allocates
 * space and passes the address). The function fills in the struct
 * through that pointer and returns it. In the disassembly, you'll
 * see an extra parameter that doesn't appear in the source.
 */
struct Point {
    double x;
    double y;
    double z;
};

struct Point make_point(double x, double y, double z) {
    struct Point p;
    p.x = x;
    p.y = y;
    p.z = z;
    return p;
}

struct Point midpoint(struct Point a, struct Point b) {
    struct Point m;
    m.x = (a.x + b.x) / 2.0;
    m.y = (a.y + b.y) / 2.0;
    m.z = (a.z + b.z) / 2.0;
    return m;
}

/* --- main: exercises each pattern --- */

int main(void) {
    /* 1. Branching */
    int temps[] = {-10, 5, 25, 40};
    for (int i = 0; i < 4; i++) {
        printf("%d°C is %s\n", temps[i], classify_temp(temps[i]));
    }

    /* 2. Array loop */
    int data[] = {3, 17, 8, 42, 1, 25, 11, 99};
    int above = sum_above_threshold(data, 8, 10);
    printf("Sum above 10: %d\n", above);

    /* 3. Pointer loop */
    const char *msg = "hello world, hello ghidra";
    int h_count = count_char(msg, 'h');
    printf("'h' appears %d times\n", h_count);

    /* 4. Nested conditions */
    printf("(5,5) valid in 10x10: %d\n", is_valid_coordinate(5, 5, 10, 10));
    printf("(15,5) valid in 10x10: %d\n", is_valid_coordinate(15, 5, 10, 10));
    printf("(-1,3) valid in 10x10: %d\n", is_valid_coordinate(-1, 3, 10, 10));

    /* 5. Many parameters */
    long w = compute_weighted(1, 2, 3, 4, 5, 6, 7, 8);
    printf("Weighted sum: %ld\n", w);

    /* 6. Struct by value */
    struct Point a = make_point(1.0, 2.0, 3.0);
    struct Point b = make_point(4.0, 5.0, 6.0);
    struct Point m = midpoint(a, b);
    printf("Midpoint: (%.1f, %.1f, %.1f)\n", m.x, m.y, m.z);

    return 0;
}
