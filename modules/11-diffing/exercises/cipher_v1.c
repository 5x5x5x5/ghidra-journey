/*
 * Module 11 Exercise: cipher_v1.c (Version 1)
 *
 * A simple encryption tool. The Makefile builds it twice:
 *   cipher_v1          the original, XOR key 0x5A
 *   cipher_v1_rekeyed  the same source with -DXOR_KEY=0x3C
 * Every function in those two sits at the same address, which is the
 * situation Program Diff is built for.
 *
 * Version 2 (cipher_v2.c) is a real new release: code was added, so
 * almost everything moved. That one needs Version Tracking.
 *
 * Changes between v1 and v2:
 *   - XOR key changes from 0x5A to 0x3C
 *   - Hardening: v2 null-terminates the output buffers. v1 leaves that
 *     to the caller, which gets away with it by printing with %.*s
 *   - Function rename: encode_buffer → transform_buffer
 *   - New feature in v2: checksum validation
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define VERSION "1.0.0"
#ifndef XOR_KEY
#define XOR_KEY 0x5A
#endif
#define MAX_INPUT 256

uint32_t compute_checksum(const uint8_t *data, size_t len) {
    uint32_t sum = 0;
    for (size_t i = 0; i < len; i++) {
        sum = (sum << 3) | (sum >> 29);
        sum ^= data[i];
    }
    return sum;
}

void encode_buffer(const uint8_t *input, uint8_t *output, size_t len) {
    for (size_t i = 0; i < len; i++) {
        uint8_t b = input[i];
        b ^= XOR_KEY;
        b = (b << 4) | (b >> 4);  /* nibble swap */
        output[i] = b;
    }
    /* No null terminator: the caller has to track the length */
}

void decode_buffer(const uint8_t *input, uint8_t *output, size_t len) {
    for (size_t i = 0; i < len; i++) {
        uint8_t b = input[i];
        b = (b << 4) | (b >> 4);  /* reverse nibble swap */
        b ^= XOR_KEY;
        output[i] = b;
    }
    /* No null terminator: the caller has to track the length */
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
        fprintf(stderr, "Usage: %s <encode|decode> <text>\n", argv[0]);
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
        encode_buffer((const uint8_t *)text, output, len);
        printf("Encoded: ");
        print_hex(output, len);

        uint32_t chk = compute_checksum(output, len);
        printf("Checksum: 0x%08x\n", chk);
    } else if (strcmp(mode, "decode") == 0) {
        /* For simplicity, decode from ASCII text (not hex) */
        decode_buffer((const uint8_t *)text, output, len);
        printf("Decoded: %.*s\n", (int)len, output);
    } else {
        fprintf(stderr, "Unknown mode: %s\n", mode);
        return 3;
    }

    return 0;
}
