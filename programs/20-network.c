// 20: a kernel over the network. USB LAN adapter, DHCP, TCP, HTTP, CRC-32, and the new kernel starts
#include "pi.h"
#include "fat.h"                                    // only because boot.h, from 13, wants it
#include "boot.h"
#include "net-usb.h"
#include "net-ip.h"
#include "net-tcp.h"
#define STAGE ((u8 *)0x2000000UL)                   // what comes from the server waits here, until it is checked
enum { ROOM = 4 << 20 };                            // 4 MB

static void number(u32 v) { if (v >= 10) number(v / 10); put('0' + v % 10); }
static void dotted(u32 ip) { for (int i = 24; i >= 0; i -= 8) { number(ip >> i & 255); if (i) put('.'); } }

// ---- DHCP: we have no address yet, so we ask everybody for one

static u32 router, dhcp_server, offered, transaction;
static char url[129];                               // the boot file that DHCP names

static void dhcp_say(u32 type) {                    // 1: DISCOVER, 3: REQUEST
    u8 *b = frame_out + 42, *o = b + 240;
    for (u32 i = 0; i < 300; i++) b[i] = 0;
    b[0] = 1; b[1] = 1; b[2] = 6; put32(b + 4, transaction); put16(b + 10, 0x8000);    // answer to everybody
    copy(b + 28, mac, 6); put32(b + 236, 0x63825363);       // the sign that options follow
    *o++ = 53; *o++ = 1; *o++ = type;
    if (type == 3) { *o++ = 50; *o++ = 4; put32(o, offered); o += 4; *o++ = 54; *o++ = 4; put32(o, dhcp_server); o += 4; }
    *o++ = 55; *o++ = 1; *o++ = 3;                  // and tell us the router
    *o = 255;
    udp(0xFFFFFFFF, 68, 67, 300);
}
static int dhcp_hears(const struct packet *p) {     // 0: not for us. Else the type: 2 OFFER, 5 ACK, 6 NAK
    if (p->protocol != UDP || p->n < 8 + 240 || get16(p->data) != 67 || get16(p->data + 2) != 68) return 0;
    const u8 *b = p->data + 8; u32 n = p->n - 8, type = 0;
    if (b[0] != 2 || get32(b + 4) != transaction || !same(b + 28, mac, 6) || get32(b + 236) != 0x63825363) return 0;
    u32 gateway = 0, server = 0;
    for (u32 i = 240; i < n && b[i] != 255; ) {     // options: number, length, so many byte
        if (b[i] == 0) { i++; continue; }           // padding
        if (i + 2 > n || i + 2 + b[i + 1] > n) return 0;
        const u8 *v = b + i + 2; u32 length = b[i + 1];
        if (b[i] == 53 && length == 1) type = v[0];
        if (b[i] == 3 && length >= 4) gateway = get32(v);
        if (b[i] == 54 && length == 4) server = get32(v);
        i += 2 + length;
    }
    if (type != 2 && type != 5) return type;
    offered = get32(b + 16); router = gateway; dhcp_server = server;
    for (int i = 0; i < 128; i++) url[i] = b[108 + i];      // url[128] stays 0
    return type;
}
static int dhcp(void) {
    struct packet p; u32 type = 1;
    transaction = micros() ^ get32(mac + 2);
    for (int tries = 0; tries < 8; tries++) {       // whatever gets lost, we ask again, each time after a longer pause, up to 8 s, and
        dhcp_say(type);                             // a random part of a second: many boards may start at once (RFC 2131, 4.1, which begins with 4 s)
        u32 pause = (1000000 << (tries < 3 ? tries : 3)) + (micros() * 2654435761u >> 12);
        for (u32 begin = micros(); micros() - begin < pause; ) {
            if (!receive(&p)) continue;
            u32 heard = dhcp_hears(&p);
            if (heard == 2 && type == 1 && offered) { type = 3; dhcp_say(type); begin = micros(); }
            if (heard == 5 && type == 3 && offered) { my_ip = offered; return 1; }
            if (heard == 6) { type = 1; break; }
        }
    }
    return 0;
}

// ---- HTTP

static u32 decimal(const char **s, u32 most) {      // reads digits; above `most` it stops growing, at most + 1
    u32 v = 0;
    while (**s >= '0' && **s <= '9') { v = v * 10 + *(*s)++ - '0'; if (v > most) v = most + 1; }
    return v;
}
static int parse_url(const char *s) {               // http://1.2.3.4:80/path, address in numbers
    const char *head = "http://";
    while (*head) if (*s++ != *head++) return 0;
    server_ip = 0;
    for (int i = 0; i < 4; i++) {
        const char *first = s; u32 v = decimal(&s, 255);
        if (s == first || v > 255 || (i < 3 && *s++ != '.')) return 0;
        server_ip = server_ip << 8 | v;
    }
    server_port = 80;
    if (*s == ':') { s++; server_port = decimal(&s, 65535); }
    return server_port && server_port <= 65535 && *s == '/';
}
static const char *path_of(const char *s) { s += 7; while (*s != '/') s++; return s; }

static u8 *body;
static u32 body_size;
static const char *get(const char *path) {
    static char request[256]; u32 length = 0, got;
    const char *parts[] = { "GET ", path, " HTTP/1.0\r\nHost: egg\r\n\r\n" };      // 1.0: the server closes at the end
    for (int i = 0; i < 3; i++)
        for (const char *s = parts[i]; *s; ) {
            if (length >= sizeof request) return "path too long";
            request[length++] = *s++;
        }
    const char *wrong = exchange(request, length, STAGE, ROOM, &got);
    if (wrong) return wrong;
    if (got < 12 || !same(STAGE, (const u8 *)"HTTP/1.", 7)) return "not HTTP";
    if (!same(STAGE + 9, (const u8 *)"200", 3)) { say("HTTP "); for (int i = 9; i < 12; i++) put(STAGE[i]); say(": "); return "no file"; }
    u32 end = 0, size = 0, told = 0;
    for (u32 i = 0; i + 4 <= got && !end; i++) if (get32(STAGE + i) == 0x0D0A0D0A) end = i + 4;         // an empty line
    if (!end) return "no end of the headers";
    const char *name = "content-length:";
    for (u32 i = 1; i + 15 < end && !told; i++) {
        if (STAGE[i - 1] != '\n') continue;           // a header begins a line
        u32 k = 0;
        while (k < 15 && (STAGE[i + k] | (STAGE[i + k] >= 'A' && STAGE[i + k] <= 'Z' ? 32 : 0)) == name[k]) k++;
        if (k < 15) continue;
        const char *s = (const char *)STAGE + i + 15;
        while (*s == ' ') s++;
        size = decimal(&s, ROOM); told = 1;
    }
    if (!told) return "no Content-Length";
    if (size != got - end) return "not as long as the server said";
    body = STAGE + end; body_size = size;
    return 0;
}

static const char *fetch(void) {                    // 0: the new kernel lies at 0x80000 and is whole
    const char *wrong = net_on();
    if (vendor) { say("usb "); hex(vendor, 4); put(':'); hex(product, 4); say(speed == 0 ? " high speed" : speed == 1 ? " full speed" : " low speed"); }
    if (configuration) { say(", ECM is configuration "); number(configuration); say(cable == 1 ? ", link up" : cable == 0 ? ", link down" : ", link unknown"); }
    if (vendor) say("\n");
    if (wrong) return wrong;
    say("mac "); for (int i = 0; i < 6; i++) { hex(mac[i], 2); if (i < 5) put(':'); }
    if (!dhcp()) return ", no address by DHCP";
    say("\nip "); dotted(my_ip); say(" router "); dotted(router); say("\n");
    if (!url[0]) { server_ip = router; server_port = 8000; }        // nothing named: a fixed place at the router
    else if (!parse_url(url)) return "the boot file is not http://address:port/path";
    const char *path = url[0] ? path_of(url) : "/kernel.img";
    say("GET http://"); dotted(server_ip); put(':'); number(server_port); say(path); say("\n");
    hop_ip = server_ip >> 8 == my_ip >> 8 ? server_ip : router;     // the same network (of 256), or through the router
    if (!find_hop()) return "no answer to ARP";
    wrong = get(path);
    if (wrong) return wrong;
    say("got "); number(body_size); say(" byte, asked again "); number(again); say(" times\n");
    u32 size = body_size;
    if (size < 8 || size > HOME - KERNEL - 0x10000) return "wrong size";       // below HOME lies our stack
    size -= 4;                                      // as in 13: the last 4 byte are the CRC-32 of the others
    u32 sum = crc32(body, size);
    if (sum != four(body + size)) return "wrong sum";
    say("crc "); hex(sum, 8); say(" ok\n");
    copy((u8 *)KERNEL, body, size);
    return 0;
}
void main(void) {
    uart_on();
    const char *wrong = fetch();
    if (wrong) { say(wrong); say(", nothing is started\n"); net_off(); return; }
    net_off();
    jump();
}
