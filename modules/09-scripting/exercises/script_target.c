/*
 * Module 9 Exercise: script_target.c
 *
 * Purpose: Give each of the three Module 9 scripts something to find.
 *
 *   FunctionCensus           the cmd_* functions are only reached through
 *                            a table of pointers, so they have no direct
 *                            callers. legacy_report is never used at all.
 *   DangerousFunctionFinder  strcpy, strcat, sprintf, and scanf call sites
 *   xor_string_decoder       three XOR-encoded strings, two different keys
 *
 * The unsafe calls are deliberate. Don't copy them into real code.
 * The encoded strings are only ever printed: this program doesn't touch
 * the file system or the network.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

/* "/var/lib/script_target/session.key" XOR 0x5C */
static const uint8_t enc_path[] = {
    0x73, 0x2a, 0x3d, 0x2e, 0x73, 0x30, 0x35, 0x3e, 0x73, 0x2f, 0x3f, 0x2e,
    0x35, 0x2c, 0x28, 0x03, 0x28, 0x3d, 0x2e, 0x3b, 0x39, 0x28, 0x73, 0x2f,
    0x39, 0x2f, 0x2f, 0x35, 0x33, 0x32, 0x72, 0x37, 0x39, 0x25,
    0x00
};

/* "maintenance mode enabled" XOR 0x5C */
static const uint8_t enc_mode[] = {
    0x31, 0x3d, 0x35, 0x32, 0x28, 0x39, 0x32, 0x3d, 0x32, 0x3f, 0x39, 0x7c,
    0x31, 0x33, 0x38, 0x39, 0x7c, 0x39, 0x32, 0x3d, 0x3e, 0x30, 0x39, 0x38,
    0x00
};

/* "telemetry.example.invalid" XOR 0xA7 */
static const uint8_t enc_host[] = {
    0xd3, 0xc2, 0xcb, 0xc2, 0xca, 0xc2, 0xd3, 0xd5, 0xde, 0x89, 0xc2, 0xdf,
    0xc6, 0xca, 0xd7, 0xcb, 0xc2, 0x89, 0xce, 0xc9, 0xd1, 0xc6, 0xcb, 0xce,
    0xc3,
    0x00
};

void reveal(const uint8_t *encoded, uint8_t key, char *out) {
    while (*encoded != 0) {
        *out++ = (char)(*encoded++ ^ key);
    }
    *out = '\0';
}

/* --- Commands, reached only through the table below --- */

/*
 * strcpy + strcat into a fixed buffer: overflows if arg is long.
 * The greeting goes through a pointer on purpose. GCC compiles
 * strcpy(line, "Hello, ") into a plain MOV, even at -O0, and then
 * there is no call left for a script to find.
 */
const char *g_greeting = "Hello, ";

void cmd_greet(const char *arg) {
    char line[32];
    strcpy(line, g_greeting);
    strcat(line, arg);
    puts(line);
}

/* sprintf with an unbounded %s: same problem, different function */
void cmd_config(const char *arg) {
    char path[64];
    char line[96];
    reveal(enc_path, 0x5C, path);
    sprintf(line, "config %s: %s", arg, path);
    puts(line);
}

/* scanf with a bare %s: no limit on what the user can type */
void cmd_ask(const char *arg) {
    char answer[16];
    printf("%s? ", arg);
    if (scanf("%s", answer) == 1) {
        printf("You said: %s\n", answer);
    }
}

void cmd_status(const char *arg) {
    char text[64];
    (void)arg;
    reveal(enc_mode, 0x5C, text);
    puts(text);
    reveal(enc_host, 0xA7, text);
    printf("reporting to %s\n", text);
}

struct Command {
    const char *name;
    void (*handler)(const char *arg);
};

static const struct Command g_commands[] = {
    { "greet",  cmd_greet  },
    { "config", cmd_config },
    { "ask",    cmd_ask    },
    { "status", cmd_status },
};

#define COMMAND_COUNT (sizeof(g_commands) / sizeof(g_commands[0]))

/* --- Dead code: compiled in, but nothing refers to it --- */

void legacy_report(int code) {
    printf("legacy report: %d\n", code);
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <greet|config|ask|status> <arg>\n", argv[0]);
        return 1;
    }

    for (size_t i = 0; i < COMMAND_COUNT; i++) {
        if (strcmp(argv[1], g_commands[i].name) == 0) {
            g_commands[i].handler(argv[2]);
            return 0;
        }
    }

    fprintf(stderr, "Unknown command: %s\n", argv[1]);
    return 2;
}
