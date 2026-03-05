/*
 * Module 7 Exercise: crypto_tool.c
 *
 * Purpose: A program with enough complexity that the decompiler's
 * raw output is hard to read — but dramatically improves when the
 * analyst applies function signatures, variable types, and renames.
 *
 * The student strips this binary, loads it into Ghidra, and
 * iteratively improves the decompiler output by:
 *   1. Overriding function signatures (especially printf/fprintf)
 *   2. Retyping variables
 *   3. Renaming variables
 *   4. Applying struct types
 *
 * Design notes:
 *   - Functions with 4-6 parameters (signature matters for readability)
 *   - Pointer-heavy code (type info critical for decompilation)
 *   - Bitwise operations (decompiler shows ugly casts without types)
 *   - A custom struct accessed through pointers
 *   - Multiple calling patterns for the same helper functions
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define KEY_LEN     16
#define BLOCK_SIZE  8

struct CryptoContext {
    uint8_t  key[KEY_LEN];
    uint32_t rounds;
    uint32_t block_count;
    uint8_t  iv[BLOCK_SIZE];
};

/* --- Key derivation --- */

void derive_key(const char *password, uint8_t *key_out, int key_len) {
    /* Simple key derivation: hash the password by repeated XOR folding.
     * Not cryptographically secure — just complex enough to look
     * interesting in the decompiler. */
    memset(key_out, 0, key_len);
    size_t pw_len = strlen(password);

    for (size_t i = 0; i < pw_len; i++) {
        key_out[i % key_len] ^= (uint8_t)password[i];
        key_out[(i + 1) % key_len] ^= (uint8_t)(password[i] >> 2);
        key_out[(i + 3) % key_len] += (uint8_t)(password[i] * 31);
    }

    /* Additional mixing rounds */
    for (int round = 0; round < 4; round++) {
        for (int j = 0; j < key_len; j++) {
            key_out[j] ^= key_out[(j + 5) % key_len];
            key_out[j] = (key_out[j] << 3) | (key_out[j] >> 5);
        }
    }
}

/* --- Block cipher (Feistel-like) --- */

static uint32_t feistel_round(uint32_t half, uint32_t subkey) {
    uint32_t x = half ^ subkey;
    x = ((x << 7) | (x >> 25)) ^ ((x << 13) | (x >> 19));
    x += subkey;
    x ^= (x >> 11);
    return x;
}

void encrypt_block(const struct CryptoContext *ctx,
                   const uint8_t *in, uint8_t *out) {
    uint32_t left, right;
    memcpy(&left, in, 4);
    memcpy(&right, in + 4, 4);

    for (uint32_t i = 0; i < ctx->rounds; i++) {
        uint32_t subkey;
        memcpy(&subkey, &ctx->key[i * 4 % KEY_LEN], 4);

        uint32_t new_right = left ^ feistel_round(right, subkey);
        left = right;
        right = new_right;
    }

    memcpy(out, &left, 4);
    memcpy(out + 4, &right, 4);
}

void decrypt_block(const struct CryptoContext *ctx,
                   const uint8_t *in, uint8_t *out) {
    uint32_t left, right;
    memcpy(&left, in, 4);
    memcpy(&right, in + 4, 4);

    for (int i = (int)ctx->rounds - 1; i >= 0; i--) {
        uint32_t subkey;
        memcpy(&subkey, &ctx->key[i * 4 % KEY_LEN], 4);

        uint32_t new_left = right ^ feistel_round(left, subkey);
        right = left;
        left = new_left;
    }

    memcpy(out, &left, 4);
    memcpy(out + 4, &right, 4);
}

/* --- CBC mode wrapper --- */

int encrypt_data(struct CryptoContext *ctx,
                 const uint8_t *plaintext, size_t len,
                 uint8_t *ciphertext) {
    if (len % BLOCK_SIZE != 0) {
        fprintf(stderr, "Error: data length %zu is not a multiple of %d\n",
                len, BLOCK_SIZE);
        return -1;
    }

    uint8_t prev_block[BLOCK_SIZE];
    memcpy(prev_block, ctx->iv, BLOCK_SIZE);
    ctx->block_count = 0;

    for (size_t offset = 0; offset < len; offset += BLOCK_SIZE) {
        uint8_t xored[BLOCK_SIZE];
        for (int j = 0; j < BLOCK_SIZE; j++) {
            xored[j] = plaintext[offset + j] ^ prev_block[j];
        }
        encrypt_block(ctx, xored, ciphertext + offset);
        memcpy(prev_block, ciphertext + offset, BLOCK_SIZE);
        ctx->block_count++;
    }

    return 0;
}

int decrypt_data(struct CryptoContext *ctx,
                 const uint8_t *ciphertext, size_t len,
                 uint8_t *plaintext) {
    if (len % BLOCK_SIZE != 0) {
        fprintf(stderr, "Error: ciphertext length %zu is not a multiple of %d\n",
                len, BLOCK_SIZE);
        return -1;
    }

    uint8_t prev_block[BLOCK_SIZE];
    memcpy(prev_block, ctx->iv, BLOCK_SIZE);
    ctx->block_count = 0;

    for (size_t offset = 0; offset < len; offset += BLOCK_SIZE) {
        uint8_t decrypted[BLOCK_SIZE];
        decrypt_block(ctx, ciphertext + offset, decrypted);
        for (int j = 0; j < BLOCK_SIZE; j++) {
            plaintext[offset + j] = decrypted[j] ^ prev_block[j];
        }
        memcpy(prev_block, ciphertext + offset, BLOCK_SIZE);
        ctx->block_count++;
    }

    return 0;
}

/* --- Hex output --- */

void print_hex(const char *label, const uint8_t *data, size_t len) {
    printf("%s: ", label);
    for (size_t i = 0; i < len; i++) {
        printf("%02x", data[i]);
        if ((i + 1) % 16 == 0 && i + 1 < len) {
            printf("\n%*s  ", (int)strlen(label), "");
        }
    }
    printf("\n");
}

/* --- Context initialization --- */

struct CryptoContext *init_context(const char *password, uint32_t rounds) {
    struct CryptoContext *ctx = malloc(sizeof(struct CryptoContext));
    if (ctx == NULL) {
        fprintf(stderr, "Fatal: failed to allocate crypto context\n");
        return NULL;
    }

    derive_key(password, ctx->key, KEY_LEN);
    ctx->rounds = rounds;
    ctx->block_count = 0;

    /* Derive IV from key */
    for (int i = 0; i < BLOCK_SIZE; i++) {
        ctx->iv[i] = ctx->key[i] ^ ctx->key[KEY_LEN - 1 - i];
    }

    return ctx;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <password> [message]\n", argv[0]);
        fprintf(stderr, "Encrypts and decrypts the message with the given password.\n");
        return 1;
    }

    const char *password = argv[1];
    const char *message = (argc > 2) ? argv[2] : "Default test message!!!!";

    /* Pad message to block size */
    size_t msg_len = strlen(message);
    size_t padded_len = ((msg_len + BLOCK_SIZE - 1) / BLOCK_SIZE) * BLOCK_SIZE;
    uint8_t *plaintext = calloc(padded_len, 1);
    if (plaintext == NULL) {
        fprintf(stderr, "Fatal: allocation failed\n");
        return 2;
    }
    memcpy(plaintext, message, msg_len);

    printf("Password:  \"%s\"\n", password);
    printf("Message:   \"%s\" (%zu bytes, padded to %zu)\n",
           message, msg_len, padded_len);

    struct CryptoContext *ctx = init_context(password, 8);
    if (ctx == NULL) {
        free(plaintext);
        return 3;
    }

    print_hex("Key", ctx->key, KEY_LEN);
    print_hex("IV", ctx->iv, BLOCK_SIZE);

    /* Encrypt */
    uint8_t *ciphertext = malloc(padded_len);
    if (ciphertext == NULL) {
        free(ctx);
        free(plaintext);
        return 4;
    }

    if (encrypt_data(ctx, plaintext, padded_len, ciphertext) != 0) {
        free(ciphertext);
        free(ctx);
        free(plaintext);
        return 5;
    }

    printf("Encrypted %u blocks\n", ctx->block_count);
    print_hex("Ciphertext", ciphertext, padded_len);

    /* Decrypt */
    uint8_t *recovered = calloc(padded_len + 1, 1);
    if (recovered == NULL) {
        free(ciphertext);
        free(ctx);
        free(plaintext);
        return 6;
    }

    if (decrypt_data(ctx, ciphertext, padded_len, recovered) != 0) {
        free(recovered);
        free(ciphertext);
        free(ctx);
        free(plaintext);
        return 7;
    }

    printf("Decrypted: \"%s\"\n", recovered);

    /* Verify */
    if (memcmp(plaintext, recovered, padded_len) == 0) {
        printf("Verification: PASS\n");
    } else {
        printf("Verification: FAIL\n");
    }

    free(recovered);
    free(ciphertext);
    free(ctx);
    free(plaintext);

    return 0;
}
