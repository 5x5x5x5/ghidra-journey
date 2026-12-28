/*
 * Module 11 Exercise: cipher_v2.c (Version 2)
 *
 * Changes from v1:
 *   - XOR key changed from 0x5A to 0x3C
 *   - Hardening: null-terminates output buffers
 *   - Function renamed: encode_buffer → transform_buffer
 *   - New feature: checksum validation on decode
 *   - Version string updated to "2.0.0"
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define VERSION "2.0.0"
#define XOR_KEY 0x3C
#define MAX_INPUT 256

uint32_t compute_checksum(const uint8_t *data, size_t len) {
    uint32_t sum = 0;
    for (size_t i = 0; i < len; i++) {
        sum = (sum << 3) | (sum >> 29);
        sum ^= data[i];
    }
    return sum;
}

int validate_checksum(const uint8_t *data, size_t len, uint32_t expected) {
    uint32_t actual = compute_checksum(data, len);
    if (actual != expected) {
        fprintf(stderr, "Checksum mismatch: expected 0x%08x, got 0x%08x\n",
                expected, actual);
        return 0;
    }
    return 1;
}

void transform_buffer(const uint8_t *input, uint8_t *output, size_t len) {
    for (size_t i = 0; i < len; i++) {
        uint8_t b = input[i];
        b ^= XOR_KEY;
        b = (b << 4) | (b >> 4);  /* nibble swap */
        output[i] = b;
    }
    output[len] = '\0';  /* FIX: null-terminate */
}

void decode_buffer(const uint8_t *input, uint8_t *output, size_t len) {
    for (size_t i = 0; i < len; i++) {
        uint8_t b = input[i];
        b = (b << 4) | (b >> 4);  /* reverse nibble swap */
        b ^= XOR_KEY;
        output[i] = b;
    }
    output[len] = '\0';  /* FIX: null-terminate */
}

void print_hex(const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        printf("%02x", data[i]);
    }
    printf("\n");
}

int main(int argc, char *argv[]) {
    printf("SimpleCipher v%s\n", VERSION);

    if (argc < 3) {
        fprintf(stderr, "Usage: %s <encode|decode> <text> [checksum]\n", argv[0]);
        return 1;
    }

    const char *mode = argv[1];
    const char *text = argv[2];
    size_t len = strlen(text);

    if (len > MAX_INPUT) {
        fprintf(stderr, "Error: input too long (max %d)\n", MAX_INPUT);
        return 2;
    }

    uint8_t output[MAX_INPUT + 1];

    if (strcmp(mode, "encode") == 0) {
        transform_buffer((const uint8_t *)text, output, len);
        printf("Encoded: ");
        print_hex(output, len);

        uint32_t chk = compute_checksum(output, len);
        printf("Checksum: 0x%08x\n", chk);
    } else if (strcmp(mode, "decode") == 0) {
        decode_buffer((const uint8_t *)text, output, len);

        /* Optional checksum validation */
        if (argc > 3) {
            uint32_t expected = (uint32_t)strtoul(argv[3], NULL, 16);
            if (!validate_checksum((const uint8_t *)text, len, expected)) {
                fprintf(stderr, "Warning: checksum validation failed\n");
            } else {
                printf("Checksum: valid\n");
            }
        }

        printf("Decoded: %s\n", output);
    } else {
        fprintf(stderr, "Unknown mode: %s\n", mode);
        return 3;
    }

    return 0;
}
