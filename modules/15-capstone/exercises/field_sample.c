/*
 * field_sample.c — Module 15: Capstone practice sample
 *
 * STOP: this file is the answer key. Work on the stripped binary first.
 *
 * Built like a small backdoor and harmless by design. It has the parts you
 * would look for in a real one (an encoded configuration, a tasking format, a
 * command table, a timing check, and a bug), but it never touches the network,
 * never starts another program, and never writes a file. Its "tasking" comes
 * from a file you name on the command line. The host name is from the range
 * reserved for documentation.
 *
 * Skills it draws on:
 *   - Structs from offsets (Module 5) and a dispatch table (Module 6)
 *   - XOR with a multi-byte key (Modules 9 and 12)
 *   - Recognizing a hash by its constants (Module 13)
 *   - Knowing when a debugger changes the result (Module 14)
 *
 * Compile: gcc -std=c11 -Wall -Wextra -O2 -fstack-protector-strong
 *              -U_FORTIFY_SOURCE -s -o field_sample field_sample.c
 */

#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define CONFIG_MAGIC 0x31474647u       /* "GFG1" */
#define TASK_MAGIC   0x4B534154u       /* "TASK" */
#define TASK_VERSION 2
#define MAX_TASK     1024
#define UNLOCK_HASH  0x54C15EE8u       /* FNV-1a of the campaign name */

/* 56 bytes, no padding */
struct config {
    uint32_t magic;
    uint16_t port;
    uint16_t interval;
    char     host[32];
    char     campaign[16];
};

/* 12-byte header, then `length` bytes of XOR-encoded payload */
struct task {
    uint32_t magic;
    uint8_t  version;
    uint8_t  opcode;
    uint16_t length;
    uint32_t checksum;                 /* FNV-1a of the payload as stored */
    uint8_t  payload[];
};

struct command {
    uint32_t opcode;
    int (*handler)(const uint8_t *payload, uint32_t length);
};

/* struct config, XORed with g_key repeated */
static const uint8_t g_config_blob[sizeof(struct config)] = {
    0x0C, 0x97, 0xE0, 0x53, 0xB0, 0xF1, 0x8B, 0x63, 0x3E, 0xA1,
    0xC3, 0x03, 0x3F, 0xB4, 0xD4, 0x4C, 0x2E, 0xA9, 0xC6, 0x0F,
    0x3B, 0xBD, 0xC2, 0x4C, 0x28, 0xBE, 0xCA, 0x62, 0x4B, 0xD1,
    0xA7, 0x62, 0x4B, 0xD1, 0xA7, 0x62, 0x4B, 0xD1, 0xA7, 0x62,
    0x23, 0xB0, 0xD5, 0x00, 0x24, 0xA3, 0x8A, 0x04, 0x22, 0xBF,
    0xC4, 0x0A, 0x4B, 0xD1, 0xA7, 0x62
};

static const uint8_t g_flag_blob[28] = {
    0x0D, 0x9D, 0xE6, 0x25, 0x30, 0xA3, 0xC2, 0x03, 0x2F, 0x8E,
    0xCE, 0x16, 0x14, 0xA5, 0xCF, 0x07, 0x25, 0x8E, 0xD7, 0x10,
    0x24, 0xA7, 0xC2, 0x3D, 0x22, 0xA5, 0xDA, 0x62
};

/* Not const: load_config() changes it if the timing check fires */
static uint8_t g_key[4] = { 0x4B, 0xD1, 0xA7, 0x62 };

static struct config g_config;

static void xor_decode(const uint8_t *in, uint8_t *out, uint32_t len) {
    for (uint32_t i = 0; i < len; i++) {
        out[i] = in[i] ^ g_key[i & 3];
    }
}

/* Kept out of line on purpose. Inlined, GCC compares the value from before the
 * final multiplication, against a constant that is not the hash. */
__attribute__((noinline))
static uint32_t fnv1a(const uint8_t *data, uint32_t len) {
    uint32_t h = 0x811C9DC5u;
    for (uint32_t i = 0; i < len; i++) {
        h = (h ^ data[i]) * 0x01000193u;
    }
    return h;
}

static long now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

/* Copies the blob, then decodes it. If somebody pauses in between, the key is
 * silently changed and the configuration comes out as garbage. No message, no
 * exit: the sample just stops being interesting. */
static int load_config(void) {
    uint8_t raw[sizeof(g_config_blob)];
    long start = now_ms();
    memcpy(raw, g_config_blob, sizeof(raw));
    if (now_ms() - start > 1000) {
        g_key[0] ^= 0xFF;
    }
    xor_decode(raw, (uint8_t *)&g_config, sizeof(g_config));
    return g_config.magic == CONFIG_MAGIC;
}

/* --- Command handlers --- */

static int cmd_status(const uint8_t *payload, uint32_t length) {
    (void)payload;
    (void)length;
    printf("%s:%u every %us [%s]\n", g_config.host, g_config.port,
           g_config.interval, g_config.campaign);
    return 0;
}

static int cmd_interval(const uint8_t *payload, uint32_t length) {
    uint8_t raw[2];
    if (length != sizeof(raw)) {
        return 1;
    }
    xor_decode(payload, raw, sizeof(raw));
    g_config.interval = (uint16_t)(raw[0] | raw[1] << 8);
    return cmd_status(NULL, 0);
}

/* The bug: `length` comes from the file and is never compared with the size
 * of the buffer. There is no strcpy or memcpy here for a script to find. */
static int cmd_note(const uint8_t *payload, uint32_t length) {
    uint8_t text[64];
    xor_decode(payload, text, length);
    text[length] = '\0';
    printf("note: %s\n", (const char *)text);
    return 0;
}

static int cmd_unlock(const uint8_t *payload, uint32_t length) {
    uint8_t flag[sizeof(g_flag_blob)];
    uint8_t name[16];
    if (length > sizeof(name)) {
        return 1;
    }
    xor_decode(payload, name, length);
    if (fnv1a(name, length) != UNLOCK_HASH) {
        return 1;
    }
    xor_decode(g_flag_blob, flag, sizeof(flag));
    puts((const char *)flag);
    return 0;
}

static const struct command g_commands[] = {
    { 0x10, cmd_status },
    { 0x21, cmd_interval },
    { 0x32, cmd_note },
    { 0x43, cmd_unlock },
};

static int run_task(const uint8_t *data, size_t size) {
    const struct task *t = (const struct task *)data;
    if (size < sizeof(*t) || t->magic != TASK_MAGIC || t->version != TASK_VERSION) {
        return 1;
    }
    if (t->length > size - sizeof(*t)) {
        return 1;
    }
    if (fnv1a(t->payload, t->length) != t->checksum) {
        return 1;
    }
    for (size_t i = 0; i < sizeof(g_commands) / sizeof(g_commands[0]); i++) {
        if (g_commands[i].opcode == t->opcode) {
            return g_commands[i].handler(t->payload, t->length);
        }
    }
    return 1;
}

int main(int argc, char *argv[]) {
    static _Alignas(struct task) uint8_t data[MAX_TASK];

    if (argc != 2 || !load_config()) {
        puts("nothing to do");
        return 1;
    }
    FILE *f = fopen(argv[1], "rb");
    if (f == NULL) {
        puts("nothing to do");
        return 1;
    }
    size_t size = fread(data, 1, sizeof(data), f);
    fclose(f);

    if (run_task(data, size) != 0) {
        puts("rejected");
        return 1;
    }
    return 0;
}
