/*
 * Module 6 Exercise: mini_server.c
 *
 * Purpose: A somewhat complex program with enough cross-references,
 * string usage, and call depth to make XREF tracing and graph
 * navigation meaningful. The student will compile this, strip it,
 * and then analyze it in Ghidra as if they didn't have the source.
 *
 * Design notes:
 *   - 12+ functions with a call depth of 4-5 levels
 *   - Rich string usage: error messages, log formats, status codes
 *   - Multiple callers for some functions (interesting XREF patterns)
 *   - A function pointer callback (indirect call — harder to trace)
 *   - Global state to find in the Symbol Tree
 *
 * The student compiles this, strips it, and pretends they've never
 * seen the source. The exercise is to reconstruct what the program
 * does using only Ghidra's navigation tools.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_CONNECTIONS 8
#define MAX_LOG_MSG     128
#define SERVER_VERSION  "MiniServ/0.4.2"
#define CONFIG_FILE     "/etc/miniserv/config.ini"

/* --- Global state --- */

int g_connection_count = 0;   /* currently open */
int g_total_accepted = 0;     /* ever accepted; also the source of IDs */
int g_request_count = 0;
int g_verbose = 0;

/* --- Logging subsystem --- */

void log_message(const char *level, const char *msg) {
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    char timebuf[32];
    strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", t);
    fprintf(stderr, "[%s] %s: %s\n", timebuf, level, msg);
}

void log_info(const char *msg) {
    log_message("INFO", msg);
}

void log_warning(const char *msg) {
    log_message("WARN", msg);
}

void log_error(const char *msg) {
    log_message("ERROR", msg);
}

/* --- Connection handling --- */

struct Connection {
    int  id;
    int  active;
    char client_addr[32];
    int  request_count;
};

struct Connection g_connections[MAX_CONNECTIONS];

int find_free_slot(void) {
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (!g_connections[i].active) {
            return i;
        }
    }
    return -1;
}

int accept_connection(const char *addr) {
    if (g_connection_count >= MAX_CONNECTIONS) {
        log_warning("Connection limit reached, rejecting");
        return -1;
    }

    int slot = find_free_slot();
    if (slot < 0) {
        log_error("No free connection slots (internal error)");
        return -1;
    }

    g_connections[slot].id = ++g_total_accepted;
    g_connections[slot].active = 1;
    strncpy(g_connections[slot].client_addr, addr, 31);
    g_connections[slot].client_addr[31] = '\0';
    g_connections[slot].request_count = 0;
    g_connection_count++;

    if (g_verbose) {
        char buf[MAX_LOG_MSG];
        snprintf(buf, sizeof(buf), "Accepted connection #%d from %s",
                 g_connections[slot].id, addr);
        log_info(buf);
    }
    return slot;
}

void close_connection(int slot) {
    if (slot < 0 || slot >= MAX_CONNECTIONS) {
        log_error("Invalid slot in close_connection");
        return;
    }
    if (!g_connections[slot].active) {
        log_warning("Closing already-inactive connection");
        return;
    }

    if (g_verbose) {
        char buf[MAX_LOG_MSG];
        snprintf(buf, sizeof(buf),
                 "Closing connection #%d (%s), served %d requests",
                 g_connections[slot].id,
                 g_connections[slot].client_addr,
                 g_connections[slot].request_count);
        log_info(buf);
    }

    g_connections[slot].active = 0;
    g_connection_count--;
}

/* --- Request processing --- */

typedef int (*request_handler_t)(const char *path, char *response, int resp_size);

int handle_status(const char *path, char *response, int resp_size) {
    (void)path;
    snprintf(response, resp_size,
             "200 OK\n%s\nConnections: %d\nRequests: %d\n",
             SERVER_VERSION, g_connection_count, g_request_count);
    return 200;
}

int handle_echo(const char *path, char *response, int resp_size) {
    /* Echo back everything after "/echo/" */
    const char *prefix = "/echo/";
    size_t plen = strlen(prefix);
    if (strlen(path) > plen) {
        snprintf(response, resp_size, "200 OK\n%s\n", path + plen);
    } else {
        snprintf(response, resp_size, "200 OK\n(empty)\n");
    }
    return 200;
}

int handle_not_found(const char *path, char *response, int resp_size) {
    snprintf(response, resp_size, "404 Not Found\nPath: %s\n", path);
    return 404;
}

/* Route dispatch — uses function pointers */
request_handler_t route_request(const char *path) {
    if (strcmp(path, "/status") == 0) {
        return handle_status;
    }
    if (strncmp(path, "/echo/", 6) == 0) {
        return handle_echo;
    }
    return handle_not_found;
}

int process_request(int slot, const char *path) {
    if (slot < 0 || slot >= MAX_CONNECTIONS || !g_connections[slot].active) {
        log_error("Request on invalid connection");
        return -1;
    }

    request_handler_t handler = route_request(path);

    char response[256];
    int status = handler(path, response, sizeof(response));

    g_connections[slot].request_count++;
    g_request_count++;

    printf("  [conn#%d] %s => %d\n", g_connections[slot].id, path, status);
    if (g_verbose) {
        printf("  Response: %s", response);
    }

    return status;
}

/* --- Server lifecycle --- */

void print_banner(void) {
    printf("=== %s ===\n", SERVER_VERSION);
    printf("Config: %s\n", CONFIG_FILE);
    printf("Max connections: %d\n", MAX_CONNECTIONS);
}

void print_stats(void) {
    printf("\n--- Server Statistics ---\n");
    printf("Total connections: %d\n", g_total_accepted);
    printf("Currently open: %d\n", g_connection_count);
    printf("Total requests served: %d\n", g_request_count);
    printf("Active connections:\n");
    int active = 0;
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (g_connections[i].active) {
            printf("  slot %d: conn#%d from %s (%d reqs)\n",
                   i, g_connections[i].id,
                   g_connections[i].client_addr,
                   g_connections[i].request_count);
            active++;
        }
    }
    if (active == 0) {
        printf("  (none)\n");
    }
}

int main(int argc, char *argv[]) {
    if (argc > 1 && strcmp(argv[1], "-v") == 0) {
        g_verbose = 1;
    }

    print_banner();
    log_info("Server starting up");

    /* Simulate some connections and requests */
    int c1 = accept_connection("192.168.1.10");
    int c2 = accept_connection("10.0.0.5");
    int c3 = accept_connection("172.16.0.99");

    if (c1 >= 0) {
        process_request(c1, "/status");
        process_request(c1, "/echo/hello");
        process_request(c1, "/nonexistent");
    }
    if (c2 >= 0) {
        process_request(c2, "/status");
        process_request(c2, "/echo/world");
    }
    if (c3 >= 0) {
        process_request(c3, "/echo/test123");
    }

    close_connection(c2);

    int c4 = accept_connection("192.168.1.20");
    if (c4 >= 0) {
        process_request(c4, "/status");
    }

    print_stats();
    log_info("Server shutting down");

    /* Cleanup */
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (g_connections[i].active) {
            close_connection(i);
        }
    }

    return 0;
}
