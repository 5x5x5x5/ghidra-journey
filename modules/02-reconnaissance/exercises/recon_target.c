/*
 * Module 2 Exercise: recon_target.c
 *
 * Purpose: A program with enough substance to produce interesting
 * differences when compiled with various linking and stripping options.
 *
 * Features designed to be visible to reconnaissance tools:
 *   - Multiple functions (visible in nm when not stripped)
 *   - Dynamic library calls: printf, strlen, malloc, free, getenv
 *     (visible in ldd, readelf dynamic section)
 *   - Embedded strings with semantic clues (visible in strings)
 *   - A global variable and a static variable (symbol table differences)
 *   - Use of environment variables (behavioral hint from strings output)
 *
 * Compile four ways and compare what each recon tool reveals:
 *   1. gcc -o target_default recon_target.c        (dynamic, symbols)
 *   2. gcc -static -o target_static recon_target.c (static, symbols)
 *   3. gcc -s -o target_stripped recon_target.c     (dynamic, stripped)
 *   4. gcc -static -s -o target_bare recon_target.c (static, stripped)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_ENTRIES 16
#define VERSION_STRING "recon_target v0.3.1-beta"
#define CONFIG_PATH "/etc/recon/config.dat"

int entry_count = 0;

static const char *fallback_user = "anonymous";

struct Entry {
    char name[32];
    int  priority;
};

void print_banner(void) {
    printf("=== %s ===\n", VERSION_STRING);
    printf("Config: %s\n", CONFIG_PATH);
}

int validate_name(const char *name) {
    if (name == NULL) {
        return 0;
    }
    size_t len = strlen(name);
    if (len == 0 || len > 31) {
        fprintf(stderr, "Error: name must be 1-31 characters\n");
        return 0;
    }
    return 1;
}

struct Entry *create_entry(const char *name, int priority) {
    struct Entry *e = malloc(sizeof(struct Entry));
    if (e == NULL) {
        fprintf(stderr, "Fatal: allocation failed\n");
        return NULL;
    }
    strncpy(e->name, name, 31);
    e->name[31] = '\0';
    e->priority = priority;
    entry_count++;
    return e;
}

void print_entry(const struct Entry *e) {
    if (e == NULL) {
        printf("  (null entry)\n");
        return;
    }
    printf("  [%d] %s (priority: %d)\n", entry_count, e->name, e->priority);
}

const char *get_username(void) {
    const char *user = getenv("USER");
    if (user == NULL) {
        fprintf(stderr, "Warning: USER not set, using fallback\n");
        return fallback_user;
    }
    return user;
}

int main(int argc, char *argv[]) {
    print_banner();

    const char *user = get_username();
    printf("Running as: %s\n", user);

    if (argc < 2) {
        fprintf(stderr, "Usage: %s <name> [priority]\n", argv[0]);
        return 1;
    }

    const char *name = argv[1];
    int priority = 5;
    if (argc > 2) {
        priority = atoi(argv[2]);
    }

    if (!validate_name(name)) {
        return 2;
    }

    struct Entry *e = create_entry(name, priority);
    if (e == NULL) {
        return 3;
    }

    printf("Created entry:\n");
    print_entry(e);

    free(e);
    printf("Done. Total entries created: %d\n", entry_count);

    return 0;
}
