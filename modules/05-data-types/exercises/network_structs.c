/*
 * Module 5 Exercise: network_structs.c
 *
 * Purpose: Demonstrate how structs appear in disassembly when
 * allocated three different ways (global, stack, heap). Without
 * type annotations, the decompiler shows raw offset arithmetic.
 * After applying struct definitions in Ghidra, the output transforms
 * into readable field accesses.
 *
 * Also demonstrates:
 *   - Struct alignment and padding
 *   - Array of structs (stride pattern in loops)
 *   - Nested struct access
 *   - Enum usage (becomes plain integers in disassembly)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define MAX_PAYLOAD 64
#define MAX_ROUTES  4

enum Protocol {
    PROTO_TCP  = 6,
    PROTO_UDP  = 17,
    PROTO_ICMP = 1
};

struct Endpoint {
    uint32_t ip;
    uint16_t port;
};

struct NetworkPacket {
    struct Endpoint src;
    struct Endpoint dst;
    uint8_t         protocol;
    uint8_t         flags;
    uint16_t        payload_len;
    char            payload[MAX_PAYLOAD];
};

struct RouteEntry {
    uint32_t network;
    uint32_t netmask;
    uint32_t gateway;
    uint16_t metric;
    char     iface[16];
};

/* ---------- Global allocation ---------- */

struct NetworkPacket g_packet;

void fill_global_packet(void) {
    g_packet.src.ip   = 0xC0A80001;  /* 192.168.0.1 */
    g_packet.src.port = 12345;
    g_packet.dst.ip   = 0x0A000001;  /* 10.0.0.1 */
    g_packet.dst.port = 80;
    g_packet.protocol = PROTO_TCP;
    g_packet.flags    = 0x02;  /* SYN */
    g_packet.payload_len = 13;
    strncpy(g_packet.payload, "Hello, server", MAX_PAYLOAD - 1);
    g_packet.payload[MAX_PAYLOAD - 1] = '\0';
}

/* ---------- Stack allocation ---------- */

void fill_stack_packet(void) {
    struct NetworkPacket pkt;
    memset(&pkt, 0, sizeof(pkt));

    pkt.src.ip   = 0x0A000002;  /* 10.0.0.2 */
    pkt.src.port = 54321;
    pkt.dst.ip   = 0xC0A80064;  /* 192.168.0.100 */
    pkt.dst.port = 443;
    pkt.protocol = PROTO_TCP;
    pkt.flags    = 0x12;  /* SYN-ACK */
    pkt.payload_len = 11;
    strncpy(pkt.payload, "TLS ClientHi", MAX_PAYLOAD - 1);

    printf("Stack packet: %u:%u -> %u:%u proto=%u len=%u\n",
           pkt.src.ip, pkt.src.port,
           pkt.dst.ip, pkt.dst.port,
           pkt.protocol, pkt.payload_len);
}

/* ---------- Heap allocation ---------- */

struct NetworkPacket *create_heap_packet(uint32_t src_ip, uint16_t src_port,
                                         uint32_t dst_ip, uint16_t dst_port,
                                         uint8_t proto, const char *data) {
    struct NetworkPacket *pkt = malloc(sizeof(struct NetworkPacket));
    if (pkt == NULL) {
        return NULL;
    }
    memset(pkt, 0, sizeof(struct NetworkPacket));

    pkt->src.ip   = src_ip;
    pkt->src.port = src_port;
    pkt->dst.ip   = dst_ip;
    pkt->dst.port = dst_port;
    pkt->protocol = proto;
    pkt->flags    = 0x10;  /* ACK */

    if (data != NULL) {
        size_t len = strlen(data);
        if (len >= MAX_PAYLOAD) {
            len = MAX_PAYLOAD - 1;
        }
        memcpy(pkt->payload, data, len);
        pkt->payload[len] = '\0';
        pkt->payload_len = (uint16_t)len;
    }
    return pkt;
}

/* ---------- Array of structs ---------- */

struct RouteEntry g_route_table[MAX_ROUTES];

void init_route_table(void) {
    g_route_table[0] = (struct RouteEntry){
        .network = 0xC0A80000, .netmask = 0xFFFFFF00,
        .gateway = 0x00000000, .metric = 0, .iface = "eth0"
    };
    g_route_table[1] = (struct RouteEntry){
        .network = 0x0A000000, .netmask = 0xFF000000,
        .gateway = 0xC0A80001, .metric = 10, .iface = "eth0"
    };
    g_route_table[2] = (struct RouteEntry){
        .network = 0xAC100000, .netmask = 0xFFF00000,
        .gateway = 0xC0A80001, .metric = 20, .iface = "eth1"
    };
    g_route_table[3] = (struct RouteEntry){
        .network = 0x00000000, .netmask = 0x00000000,
        .gateway = 0xC0A800FE, .metric = 100, .iface = "eth0"
    };
}

struct RouteEntry *lookup_route(uint32_t dest_ip) {
    struct RouteEntry *best = NULL;
    uint16_t best_metric = 0xFFFF;

    for (int i = 0; i < MAX_ROUTES; i++) {
        if ((dest_ip & g_route_table[i].netmask) == g_route_table[i].network) {
            if (g_route_table[i].metric < best_metric) {
                best = &g_route_table[i];
                best_metric = g_route_table[i].metric;
            }
        }
    }
    return best;
}

/* ---------- Print helpers ---------- */

void print_ip(uint32_t ip) {
    printf("%u.%u.%u.%u",
           (ip >> 24) & 0xFF, (ip >> 16) & 0xFF,
           (ip >> 8) & 0xFF, ip & 0xFF);
}

void print_packet(const struct NetworkPacket *pkt) {
    printf("Packet: ");
    print_ip(pkt->src.ip);
    printf(":%u -> ", pkt->src.port);
    print_ip(pkt->dst.ip);
    printf(":%u proto=%u flags=0x%02x payload(%u)=\"%s\"\n",
           pkt->dst.port, pkt->protocol, pkt->flags,
           pkt->payload_len, pkt->payload);
}

void print_route(const struct RouteEntry *r) {
    printf("  ");
    print_ip(r->network);
    printf("/%u via ", __builtin_popcount(r->netmask));
    print_ip(r->gateway);
    printf(" metric %u dev %s\n", r->metric, r->iface);
}

int main(void) {
    /* Global packet */
    fill_global_packet();
    printf("Global: ");
    print_packet(&g_packet);

    /* Stack packet */
    fill_stack_packet();

    /* Heap packet */
    struct NetworkPacket *heap_pkt = create_heap_packet(
        0xC0A80005, 8080,
        0x08080808, 53,
        PROTO_UDP, "dns query"
    );
    if (heap_pkt != NULL) {
        printf("Heap:   ");
        print_packet(heap_pkt);
        free(heap_pkt);
    }

    /* Route table */
    init_route_table();
    printf("\nRoute table:\n");
    for (int i = 0; i < MAX_ROUTES; i++) {
        print_route(&g_route_table[i]);
    }

    /* Route lookup */
    uint32_t test_dest = 0x0A010203;  /* 10.1.2.3 */
    struct RouteEntry *route = lookup_route(test_dest);
    printf("\nLookup ");
    print_ip(test_dest);
    if (route != NULL) {
        printf(" => via ");
        print_ip(route->gateway);
        printf(" dev %s\n", route->iface);
    } else {
        printf(" => no route found\n");
    }

    return 0;
}
