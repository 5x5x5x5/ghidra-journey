/*
 * algo_box.c — Module 13: Recognizing Algorithms
 *
 * STOP: this file is the answer key. Work on the stripped binary first.
 *
 * Four well-known algorithms, picked because each one gives itself away
 * differently:
 *   1. FNV-1a   — two magic constants. Hides the command names: the binary
 *                 holds hashes of the names, not the names themselves
 *   2. CRC-32   — one magic constant, and a lookup table that only exists
 *                 at runtime
 *   3. Base64   — a 64-character alphabet, but not the standard one
 *   4. RC4      — no constants at all. Only the shape of the loops
 *
 * Compile: gcc -std=c11 -Wall -Wextra -O1 -fno-inline -s -o algo_box algo_box.c
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* FNV-1a hashes of the command names. Only these numbers reach the binary. */
#define CMD_CHECKSUM 0x6015CB92u
#define CMD_WRAP     0x7FDBF4A5u
#define CMD_REVEAL   0x758F29D0u

#define MAX_TEXT 192

/* The standard alphabet with both groups of letters rotated by 13. A tool
 * that assumes standard Base64 decodes this without complaint, into garbage. */
static const char g_alphabet[] =
    "NOPQRSTUVWXYZABCDEFGHIJKLMnopqrstuvwxyzabcdefghijklm0123456789+/";

/* RC4, then Base64 with the alphabet above */
static const char g_blob[] =
    "ABa8iDS6UbJ2Zu9qW5laRX88dJ+QzliStod4TpZzH1EHMjBGk0+u9Cd9RUba0ziJ";

static const uint8_t g_rc4_key[8] = {
    0x9C, 0x41, 0xE7, 0x05, 0xB2, 0xD8, 0x13, 0x6F
};

/* CRC-32 of the decrypted message, to prove the decryption worked */
#define BLOB_CRC 0x6374F6D8u

/* Filled in by crc32_init(). On disk this is empty .bss, so a search for the
 * well-known table values finds nothing. */
static uint32_t g_crc_table[256];

/* --- 1. FNV-1a: XOR a byte in, multiply by a prime --- */

static uint32_t fnv1a(const char *s) {
    uint32_t h = 0x811C9DC5u;          /* offset basis */
    while (*s != '\0') {
        h ^= (uint8_t)*s++;
        h *= 0x01000193u;              /* FNV prime */
    }
    return h;
}

/* --- 2. CRC-32: build the table, then shift, look up, XOR --- */

static void crc32_init(void) {
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i;
        for (int bit = 0; bit < 8; bit++) {
            c = (c & 1) ? (c >> 1) ^ 0xEDB88320u : c >> 1;
        }
        g_crc_table[i] = c;
    }
}

static uint32_t crc32(const uint8_t *data, size_t len) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        c = (c >> 8) ^ g_crc_table[(c ^ data[i]) & 0xFF];
    }
    return c ^ 0xFFFFFFFFu;
}

/* --- 3. Base64: 3 bytes in, 4 characters out, 6 bits each --- */

static void b64_encode(const uint8_t *in, size_t len, char *out) {
    size_t o = 0;
    for (size_t i = 0; i < len; i += 3) {
        uint32_t v = (uint32_t)in[i] << 16;
        if (i + 1 < len) v |= (uint32_t)in[i + 1] << 8;
        if (i + 2 < len) v |= in[i + 2];
        out[o++] = g_alphabet[(v >> 18) & 63];
        out[o++] = g_alphabet[(v >> 12) & 63];
        out[o++] = (i + 1 < len) ? g_alphabet[(v >> 6) & 63] : '=';
        out[o++] = (i + 2 < len) ? g_alphabet[v & 63] : '=';
    }
    out[o] = '\0';
}

static size_t b64_decode(const char *in, uint8_t *out) {
    size_t o = 0;
    uint32_t v = 0;
    int bits = 0;
    for (; *in != '\0' && *in != '='; in++) {
        const char *p = strchr(g_alphabet, *in);
        if (p == NULL) {
            break;
        }
        v = (v << 6) | (uint32_t)(p - g_alphabet);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out[o++] = (uint8_t)(v >> bits);
        }
    }
    return o;
}

/* --- 4. RC4: fill 0..255, shuffle with the key, then swap and XOR --- */

static void rc4(const uint8_t *key, size_t keylen, uint8_t *data, size_t len) {
    uint8_t s[256];
    for (int i = 0; i < 256; i++) {
        s[i] = (uint8_t)i;
    }
    uint8_t j = 0;
    for (int i = 0; i < 256; i++) {
        j = (uint8_t)(j + s[i] + key[(size_t)i % keylen]);
        uint8_t t = s[i];
        s[i] = s[j];
        s[j] = t;
    }
    uint8_t a = 0, b = 0;
    for (size_t n = 0; n < len; n++) {
        a = (uint8_t)(a + 1);
        b = (uint8_t)(b + s[a]);
        uint8_t t = s[a];
        s[a] = s[b];
        s[b] = t;
        data[n] ^= s[(uint8_t)(s[a] + s[b])];
    }
}

/* --- Commands --- */

static int do_reveal(void) {
    uint8_t buf[sizeof(g_blob)];
    size_t len = b64_decode(g_blob, buf);
    rc4(g_rc4_key, sizeof(g_rc4_key), buf, len);
    if (crc32(buf, len) != BLOB_CRC) {
        puts("integrity check failed");
        return 1;
    }
    printf("%.*s\n", (int)len, (const char *)buf);
    return 0;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("usage: %s <command> [text]\n", argv[0]);
        return 1;
    }
    const char *text = argc > 2 ? argv[2] : "";
    size_t len = strlen(text);
    if (len > MAX_TEXT) {
        puts("text too long");
        return 1;
    }
    crc32_init();

    switch (fnv1a(argv[1])) {
    case CMD_CHECKSUM:
        printf("%08x\n", crc32((const uint8_t *)text, len));
        return 0;
    case CMD_WRAP: {
        char out[(MAX_TEXT / 3 + 1) * 4 + 1];
        b64_encode((const uint8_t *)text, len, out);
        puts(out);
        return 0;
    }
    case CMD_REVEAL:
        return do_reveal();
    default:
        puts("unknown command");
        return 1;
    }
}
