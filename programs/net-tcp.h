// net-tcp.h: a TCP client that sends one request and takes all that comes until the other side closes
enum { FIN = 1, SYN = 2, RST = 4, PSH = 8, ACK = 16 };
enum { SEGMENT = 1460, WINDOW = 4 * SEGMENT };
static u32 server_ip, server_port, port;            // port: ours
static u32 sent, wanted;                            // the number of our next byte, and of the next byte we want from the server
static u32 again;                                   // how often something had to be asked a second time

static void segment(u32 number, u32 flags, const char *data, u32 n) {
    u8 *t = frame_out + 34; u32 header = flags & SYN ? 24 : 20;
    put16(t, port); put16(t + 2, server_port); put32(t + 4, number); put32(t + 8, flags & ACK ? wanted : 0);
    t[12] = header / 4 << 4; t[13] = flags; put16(t + 14, WINDOW); put32(t + 16, 0);
    if (flags & SYN) put32(t + 20, 0x02040000 | SEGMENT);          // option: the longest segment we take
    copy(t + header, (const u8 *)data, n);
    put16(t + 16, checksum(pseudo(my_ip, server_ip, TCP, header + n), t, header + n));
    ipv4(server_ip, TCP, header + n);
}
// Sends the request and puts what the server says into `into`. 0: all of it is there, *got byte
static const char *exchange(const char *request, u32 length, u8 *into, u32 room, u32 *got) {
    struct packet p;
    port = 0xC000 | (micros() & 0x3FFF); sent = micros();
    u32 kept_from = 0, kept_to = 0;                 // a piece that came too early lies in `into` already; 0 = none
    u32 open = 0, acked = 0, quiet = 0, last = micros() - 2000000;  // long ago: the first SYN goes out at once
    *got = 0;
    for (;;) {
        if (micros() - last > 1000000) {            // a second without anything: say the last thing again
            if (quiet == 10) return "the server does not answer";
            if (quiet++) again++;
            if (!open) segment(sent, SYN, 0, 0);
            else if (!acked) segment(sent, ACK | PSH, request, length);
            else segment(sent + length, ACK, 0, 0);
            last = micros();
        }
        if (!receive(&p) || p.protocol != TCP || p.from != server_ip) continue;
        const u8 *t = p.data; u32 header = (t[12] >> 4) * 4, flags = t[13], number = get32(t + 4), theirs = get32(t + 8);
        if (get16(t) != server_port || get16(t + 2) != port || header < 20 || header > p.n) continue;
        if (flags & RST) {                          // only with the right number is it from the server (RFC 9293, 3.10.7)
            if (open ? number == wanted : flags & ACK && theirs == sent + 1) return "the server refused the connection";
            if (open && number - wanted < WINDOW) segment(sent + length, ACK, 0, 0);       // nearly right: a true server answers this with the right one
            continue;
        }
        if (!open) {                                // the answer to our SYN
            if ((flags & (SYN | ACK)) != (SYN | ACK) || theirs != sent + 1) continue;
            sent++; wanted = number + 1; open = 1; quiet = 0; last = micros();
            segment(sent, ACK | PSH, request, length);
            continue;
        }
        if (flags & ACK && theirs == sent + length) acked = 1;
        u32 n = p.n - header, skip = wanted - number;          // skip: how much of this segment we have already
        if (skip > n) {                             // not the next one: a hole lies before it, or it is old
            u32 hole = number - wanted;             // an old one gives a huge number here
            if (n && hole < room - *got && n <= room - *got - hole) {          // keep it, if it fits to what is kept
                u32 from = *got + hole, to = from + n;
                if (!kept_to) kept_from = from, kept_to = from;
                if (from <= kept_to && to >= kept_from) {
                    copy(into + from, t + header, n);
                    if (from < kept_from) kept_from = from;
                    if (to > kept_to) kept_to = to;
                }
            }
            again++; segment(sent + length, ACK, 0, 0);        // ask for the next one
            continue;
        }
        const u8 *data = t + header + skip; n -= skip;
        if (n > room - *got) return "too long";
        copy(into + *got, data, n); *got += n; wanted += n;
        if (kept_to && *got >= kept_from) {         // the hole is filled: what was kept counts now
            if (kept_to > *got) wanted += kept_to - *got, *got = kept_to, flags &= ~FIN;
            kept_to = 0;
        }
        if (flags & FIN) {                          // the server has no more: we close too
            wanted++; segment(sent + length, ACK | FIN, 0, 0);
            return 0;
        }
        if (n) quiet = 0, last = micros();
        if (p.n > header) segment(sent + length, ACK, 0, 0);
    }
}
