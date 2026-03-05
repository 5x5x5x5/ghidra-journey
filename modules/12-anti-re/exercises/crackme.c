/*
 * Module 12 Exercise: crackme.c
 *
 * A purpose-built crackme binary with multiple anti-RE techniques:
 *   1. XOR-encoded key string (not visible in plain strings output)
 *   2. Anti-debug check (detects /proc/self/status TracerPid)
 *   3. Opaque predicate (always-true condition that confuses the graph)
 *   4. Junk computation (dead code that wastes analyst time)
 *   5. Indirect function call through computed pointer
 *
 * The student must:
 *   - Identify and decode the XOR-encoded key
 *   - Find and patch out the anti-debug check
 *   - Recognize the opaque predicate as always-true
 *   - Ignore the junk computation
 *   - Determine the correct password and extract the flag
 *
 * Build: gcc -O0 -Wall -o crackme crackme.c && strip crackme
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

/* XOR-encoded secret key: "openghidra" XOR'd with 0x42 */
static uint8_t g_encoded_key[] = {
    0x2d, 0x32, 0x27, 0x2c, 0x25, 0x2a, 0x2b, 0x26, 0x30, 0x23, 0x00
};
#define KEY_XOR_BYTE 0x42

/* XOR-encoded flag: "FLAG{ghidra_m4ster}" XOR'd with 0x77 */
static uint8_t g_encoded_flag[] = {
    0x31, 0x3b, 0x36, 0x30, 0x0c, 0x10, 0x1f, 0x1e, 0x13, 0x05, 0x16, 0x28,
    0x1a, 0x43, 0x04, 0x03, 0x12, 0x05, 0x0a, 0x00
};
#define FLAG_XOR_BYTE 0x77

/* --- Anti-debug check --- */

/*
 * Reads /proc/self/status and checks if TracerPid is non-zero.
 * If a debugger is attached, TracerPid will be the debugger's PID.
 * Returns 1 if debugger detected, 0 if clean.
 */
int check_debugger(void) {
    FILE *f = fopen("/proc/self/status", "r");
    if (f == NULL) {
        return 0;  /* can't check, assume clean */
    }

    char line[256];
    while (fgets(line, sizeof(line), f) != NULL) {
        if (strncmp(line, "TracerPid:", 10) == 0) {
            int pid = atoi(line + 10);
            fclose(f);
            return (pid != 0) ? 1 : 0;
        }
    }
    fclose(f);
    return 0;
}

/* --- XOR decode --- */

void xor_decode(const uint8_t *encoded, char *decoded, uint8_t key) {
    size_t i = 0;
    while (encoded[i] != 0) {
        decoded[i] = (char)(encoded[i] ^ key);
        i++;
    }
    decoded[i] = '\0';
}

/* --- Opaque predicate --- */

/*
 * This function always returns 1. It exploits the mathematical
 * fact that x^2 + x is always even (for any integer x). But the
 * compiler can't easily prove this at compile time with -O0, so
 * the conditional branch appears in the disassembly and confuses
 * the control flow graph.
 */
int opaque_check(int x) {
    int val = x * x + x;
    if (val % 2 == 0) {
        return 1;  /* always takes this path */
    }
    /* This code is unreachable but looks real */
    fprintf(stderr, "CRITICAL: integrity check failed\n");
    exit(99);
    return 0;
}

/* --- Junk computation (dead code) --- */

/*
 * This function looks important but its result is never used.
 * It's designed to waste the analyst's time if they try to
 * understand every function before identifying the important ones.
 */
int junk_computation(int seed) {
    int a = seed ^ 0xDEADBEEF;
    int b = a * 31 + 7;
    int c = (b >> 3) ^ (a << 5);
    int d = c + b - a;
    for (int i = 0; i < 10; i++) {
        d = (d * 37 + i) ^ (d >> 4);
    }
    return d;
}

/* --- Key validation (indirect call) --- */

typedef int (*validator_fn)(const char *, const char *);

int validate_key(const char *input, const char *expected) {
    return (strcmp(input, expected) == 0) ? 1 : 0;
}

/* --- Main logic --- */

int main(int argc, char *argv[]) {
    printf("=== CrackMe Challenge ===\n");

    /* Anti-debug check */
    if (check_debugger()) {
        fprintf(stderr, "Error: environment check failed\n");
        return 1;
    }

    /* Opaque predicate — always passes but clutters the graph */
    int check_val = (argc > 0) ? argc : 1;
    if (!opaque_check(check_val)) {
        fprintf(stderr, "Integrity error\n");
        return 1;
    }

    /* Junk computation — result is discarded */
    int junk = junk_computation(42);
    (void)junk;  /* explicitly unused */

    if (argc < 2) {
        fprintf(stderr, "Usage: %s <password>\n", argv[0]);
        return 1;
    }

    /* Decode the secret key at runtime */
    char secret_key[32];
    xor_decode(g_encoded_key, secret_key, KEY_XOR_BYTE);

    /* Validate input against decoded key using indirect call */
    validator_fn validate = validate_key;
    int result = validate(argv[1], secret_key);

    if (result) {
        /* Decode and print the flag */
        char flag[64];
        xor_decode(g_encoded_flag, flag, FLAG_XOR_BYTE);
        printf("Correct! %s\n", flag);
    } else {
        printf("Wrong password. Try again.\n");
    }

    return 0;
}
