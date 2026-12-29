/*
 * runtime_target.c — Module 14: Dynamic Analysis
 *
 * STOP: this file is the answer key. Work on the stripped binary first.
 *
 * A harmless program whose interesting parts are tedious to work out by
 * reading and quick to see by running:
 *   - A key that comes out of a 5000-round loop. You can read the loop, but
 *     you can't do it in your head
 *   - Strings encoded with that key, including the name of a file it opens
 *   - A call through a table of scrambled pointers
 *
 * It also has a path that a normal run never takes, to show what running a
 * program *doesn't* tell you.
 *
 * Compile: gcc -std=c11 -Wall -Wextra -O1 -fno-inline -s -o runtime_target runtime_target.c
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef void (*handler_t)(void);

static uint32_t g_key;
static uintptr_t g_slots[2];           /* handler addresses XOR a mask */

/* Encoded with the runtime key. Plaintext: "gj-settings.txt" */
static const uint8_t g_enc_path[16] = {
    0xE2, 0xC6, 0x6A, 0xFF, 0xFC, 0xFC, 0x17, 0xC1, 0xD3, 0xF3,
    0x7C, 0xFA, 0xA5, 0x88, 0x5F, 0xF0
};

/* Plaintext: "extended" */
static const uint8_t g_enc_word[9] = {
    0xE0, 0xD4, 0x33, 0xE9, 0xF7, 0xEC, 0x06, 0xCC, 0xBD
};

/* Printed only on the path a normal run doesn't take */
static const uint8_t g_enc_note[55] = {
    0xD6, 0xD8, 0x26, 0xF8, 0xF0, 0xEB, 0x43, 0xC9, 0xD3, 0xF5,
    0x63, 0xAD, 0xA2, 0x99, 0x58, 0xD0, 0x93, 0xB3, 0x42, 0x72,
    0x6D, 0x18, 0xA7, 0x50, 0x44, 0x77, 0xDF, 0x54, 0x20, 0x14,
    0xF3, 0x6E, 0x45, 0x1E, 0xD2, 0x02, 0x17, 0xC1, 0x2D, 0xEF,
    0xBD, 0xDD, 0x1B, 0x94, 0xC1, 0xE2, 0x64, 0xA6, 0xB0, 0x98,
    0x37, 0x95, 0x9D, 0xF6, 0x33
};

/* A xorshift generator, run far too often to follow by hand */
static uint32_t derive_key(uint32_t s) {
    for (int i = 0; i < 5000; i++) {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
    }
    return s;
}

/* Each byte is XORed with one byte of the key and with its own position */
static void decode(const uint8_t *in, char *out, size_t len) {
    for (size_t i = 0; i < len; i++) {
        out[i] = (char)(in[i] ^ (uint8_t)(g_key >> (8 * (i % 4))) ^ (uint8_t)(i * 7));
    }
}

static void run_default(void) {
    puts("mode: default");
}

static void run_extended(void) {
    char note[sizeof(g_enc_note)];
    decode(g_enc_note, note, sizeof(note));
    puts("mode: extended");
    puts(note);
}

/* Which slot to use depends on the contents of a file */
static int choose_mode(void) {
    char path[sizeof(g_enc_path)];
    char word[sizeof(g_enc_word)];
    char line[32];

    decode(g_enc_path, path, sizeof(path));
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        return 0;
    }
    if (fgets(line, sizeof(line), f) == NULL) {
        line[0] = '\0';
    }
    fclose(f);
    line[strcspn(line, "\r\n")] = '\0';

    decode(g_enc_word, word, sizeof(word));
    return strcmp(line, word) == 0;
}

int main(void) {
    g_key = derive_key(0x1D2C3B4Au);

    uintptr_t mask = (uintptr_t)g_key * 0x10001u;
    g_slots[0] = (uintptr_t)run_default ^ mask;
    g_slots[1] = (uintptr_t)run_extended ^ mask;

    handler_t handler = (handler_t)(g_slots[choose_mode()] ^ mask);
    handler();
    return 0;
}
