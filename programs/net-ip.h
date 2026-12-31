// net-ip.h: Ethernet, ARP, IPv4 and UDP. Numbers on the wire have the high byte first
enum { ARP = 0x0806, IPV4 = 0x0800, TCP = 6, UDP = 17 };
static u32 my_ip, hop_ip;                           // our address, and the one the frames go to first
static u8 hop_mac[6], frame_out[FRAME] BUFFER;
static int hop_known;

static u32 get16(const u8 *p) { return p[0] << 8 | p[1]; }
static u32 get32(const u8 *p) { return get16(p) << 16 | get16(p + 2); }
static void put16(u8 *p, u32 v) { p[0] = v >> 8; p[1] = v; }
static void put32(u8 *p, u32 v) { put16(p, v >> 16); put16(p + 2, v); }
static void copy(u8 *to, const u8 *from, u32 n) { while (n--) *to++ = *from++; }
static int same(const u8 *a, const u8 *b, u32 n) { while (n--) if (*a++ != *b++) return 0; return 1; }

// The internet checksum: add all 16-bit words, add the carries back, turn all bits round
static u32 add(u32 sum, const u8 *p, u32 n) {
    for (; n > 1; n -= 2, p += 2) sum += get16(p);
    if (n) sum += p[0] << 8;
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    return sum;
}
static u32 checksum(u32 sum, const u8 *p, u32 n) { return ~add(sum, p, n) & 0xFFFF; }  // of something that is right: 0
static u32 pseudo(u32 from, u32 to, u32 protocol, u32 n) {                             // TCP and UDP count the addresses in
    u32 s = (from >> 16) + (from & 0xFFFF) + (to >> 16) + (to & 0xFFFF) + protocol + n;
    return (s & 0xFFFF) + (s >> 16);
}
static void ethernet(const u8 *to, u32 type, u32 n) {       // n byte lie in frame_out + 14 already
    copy(frame_out, to, 6); copy(frame_out + 6, mac, 6); put16(frame_out + 12, type);
    for (; n < 46; n++) frame_out[14 + n] = 0;              // a frame has at least 60 byte
    net_send(frame_out, 14 + n);
}
static void arp(u32 operation, const u8 *to_mac, u32 to_ip) {       // 1: who has to_ip? 2: I have, this is my MAC
    u8 *a = frame_out + 14;
    put16(a, 1); put16(a + 2, IPV4); a[4] = 6; a[5] = 4; put16(a + 6, operation);
    copy(a + 8, mac, 6); put32(a + 14, my_ip);
    for (int i = 0; i < 6; i++) a[18 + i] = operation == 2 ? to_mac[i] : 0;
    put32(a + 24, to_ip);
    ethernet(to_mac, ARP, 28);
}
static void ipv4(u32 to, u32 protocol, u32 n) {             // the n byte of TCP or UDP lie in frame_out + 34 already
    static const u8 everybody[6] = { 255, 255, 255, 255, 255, 255 };
    u8 *ip = frame_out + 14;
    ip[0] = 0x45; ip[1] = 0; put16(ip + 2, 20 + n); put32(ip + 4, 0x4000);     // version 4, 5 words; do not fragment
    ip[8] = 64; ip[9] = protocol; put16(ip + 10, 0); put32(ip + 12, my_ip); put32(ip + 16, to);
    put16(ip + 10, checksum(0, ip, 20));
    ethernet(to == 0xFFFFFFFF ? everybody : hop_mac, IPV4, 20 + n);
}
static void udp(u32 to, u32 from_port, u32 to_port, u32 n) {        // the data lies in frame_out + 42 already
    u8 *u = frame_out + 34;
    put16(u, from_port); put16(u + 2, to_port); put16(u + 4, 8 + n); put16(u + 6, 0);
    u32 sum = checksum(pseudo(my_ip, to, UDP, 8 + n), u, 8 + n);
    put16(u + 6, sum ? sum : 0xFFFF);                       // 0 would mean: no checksum
    ipv4(to, UDP, 8 + n);
}

struct packet { u32 from, protocol, n; const u8 *data; };   // what came in an IPv4 packet for us

// Takes one frame, if one has come. ARP is answered here. 1: p says what else it was
static int receive(struct packet *p) {
    u32 length = net_receive();
    if (length < 14) return 0;
    const u8 *a = frame_in + 14;
    if (get16(frame_in + 12) == ARP) {
        if (length < 14 + 28 || get16(a + 2) != IPV4 || a[4] != 6 || a[5] != 4 || !my_ip || get32(a + 24) != my_ip) return 0;
        if (get16(a + 6) == 1) arp(2, a + 8, get32(a + 14));
        if (get16(a + 6) == 2 && get32(a + 14) == hop_ip) copy(hop_mac, a + 8, 6), hop_known = 1;
        return 0;
    }
    if (get16(frame_in + 12) != IPV4 || length < 14 + 20) return 0;
    u32 header = (a[0] & 15) * 4, total = get16(a + 2);
    if (a[0] >> 4 != 4 || header < 20 || total < header || total > length - 14) return 0;  // no length is believed
    if (checksum(0, a, header) || get16(a + 6) & 0x3FFF) return 0;                          // damaged, or a fragment
    u32 to = get32(a + 16);
    if (my_ip && to != my_ip && to != 0xFFFFFFFF) return 0;
    p->from = get32(a + 12); p->protocol = a[9]; p->data = a + header; p->n = total - header;
    if (p->protocol == TCP && (p->n < 20 || checksum(pseudo(p->from, to, TCP, p->n), p->data, p->n))) return 0;
    if (p->protocol == UDP) {
        if (p->n < 8) return 0;
        u32 n = get16(p->data + 4);
        if (n < 8 || n > p->n || (get16(p->data + 6) && checksum(pseudo(p->from, to, UDP, n), p->data, n))) return 0;
        p->n = n;
    }
    return 1;
}
static int find_hop(void) {                         // ARP: which MAC address has hop_ip? Asked 5 times
    static const u8 everybody[6] = { 255, 255, 255, 255, 255, 255 };
    struct packet p;
    hop_known = 0;
    for (int tries = 0; tries < 5; tries++) {
        arp(1, everybody, hop_ip);
        for (u32 begin = micros(); micros() - begin < 1000000; ) {
            receive(&p);
            if (hop_known) return 1;
        }
    }
    return 0;
}
