// USB LAN adapters, and what is at the other end of the LAN cable. Included by ../usb/model.cpp after the controller's own part.
// The descriptors are those of real adapters at high speed, as people published them with lsusb -v:
//   RTL8153  0bda:8153, bcdDevice 30.00   forums.balena.io/t/usb-to-ethernet-modules/81468   (both configurations, 39 and 80 byte)
//   RTL8152  0bda:8152, bcdDevice 20.00   pastebin.com/85iV8q75   (the same layout, 100 mA)
//   AX88179  0b95:1790, bcdDevice 1.00    bugzilla.redhat.com/show_bug.cgi?id=1289801   (one configuration, 39 byte)
// How they behave is not in there. That comes from USB 2.0 and from from the class specification for Ethernet, "ECM 1.2" and "CDC 1.2"
// (usb.org, CDC1.2_WMC1.1). When exactly a notice comes, how much room there is and all delays are ASSUMED

static const u8 rtl8153_device[18] = { 18, 1, 0x10, 2, 0, 0, 0, 64, 0xDA, 0x0B, 0x53, 0x81, 0x00, 0x30, 1, 2, 6, 2 };
static const u8 rtl8152_device[18] = { 18, 1, 0x10, 2, 0, 0, 0, 64, 0xDA, 0x0B, 0x52, 0x81, 0x00, 0x20, 1, 2, 3, 2 };
static const u8 ax88179_device[18] = { 18, 1, 0x10, 2, 255, 255, 0, 64, 0x95, 0x0B, 0x90, 0x17, 0x00, 0x01, 1, 2, 3, 1 };
static const u8 rtl_own_way[39] = { 9, 2, 39, 0, 1, 1, 0, 0xA0, 175,  9, 4, 0, 0, 3, 255, 255, 0, 0,
    7, 5, 0x81, 2, 0, 2, 0,  7, 5, 0x02, 2, 0, 2, 0,  7, 5, 0x83, 3, 2, 0, 8 };
static const u8 rtl_ecm[80] = { 9, 2, 80, 0, 2, 2, 0, 0xA0, 175,  9, 4, 0, 0, 1, 2, 6, 0, 5,
    5, 0x24, 0, 0x10, 1,  5, 0x24, 6, 0, 1,  13, 0x24, 15, 3, 0, 0, 0, 0, 0xEA, 0x05, 0, 0, 0,  7, 5, 0x83, 3, 16, 0, 8,
    9, 4, 1, 0, 0, 10, 0, 0, 0,  9, 4, 1, 1, 2, 10, 0, 0, 4,  7, 5, 0x81, 2, 0, 2, 0,  7, 5, 0x02, 2, 0, 2, 0 };
static const u8 ax88179_config[39] = { 9, 2, 39, 0, 1, 1, 0, 0xA0, 124,  9, 4, 0, 0, 3, 255, 255, 0, 4,
    7, 5, 0x81, 3, 8, 0, 11,  7, 5, 0x82, 2, 0, 2, 0,  7, 5, 0x03, 2, 0, 2, 0 };
static const char *const mac_text = "02EC00AB1C5D";         // made up, and marked as such by the 02

struct Frame { ns when; int n; u8 b[1536]; };
struct Notice { ns when; int n; u8 b[16]; };
static struct Lan {
    int setting, filter, pid_in, pid_out, pid_notice, bulk; bool halted, out_halted;
    u8 own[80];                                     // the ECM configuration at another speed
    ns link_after, link_at; bool cable, tells_link, tells_speed, speed_first;        // link_after: so long the two ends of the cable talk about the speed
    Notice notices[4]; int notice_count, notice_at;
    Frame queue[40]; int first, count, sent;        // to the host. sent: so many byte of the first frame are over
    u8 from_host[4096]; int have;                   // from the host, until a short packet
    ns out_busy_from, out_busy_until, in_busy_from, in_busy_until, answer_after; bool small; ns no_room;     // small: it takes one packet and then says NYET for a moment
    int halt_at, halt_out_at, flip_in, flip_out; bool refuse_filter, refuse_setting;
    int good, bad, dropped, zero_packets, twice, replies;      // frames that arrived whole, or broken, or without a link
} lan;

// What goes wrong on the wire: packet number `at` with data at this endpoint, and `times` after it
struct Fault { int ep; bool in; int at, times, what; } static faults[4]; static int fault_count, seen[2][16];
static void on_the_way(int ep, bool in, int at, int what, int times = 1) { faults[fault_count++] = { ep, in, at, times, what }; }
static int wire(Dev *, int ep, bool in, int) {
    int k = ++seen[in][ep];
    for (int i = 0; i < fault_count; i++) {
        Fault &f = faults[i];
        if (f.ep == ep && f.in == in && k >= f.at && f.times) { f.times--; return f.what; }
    }
    return FINE;
}
static const char *left_over() { for (int i = 0; i < fault_count; i++) if (faults[i].times) return "x"; return lan.halt_at || lan.halt_out_at || lan.flip_in || lan.flip_out ? "x" : 0; }

static void notice(ns when, u8 kind, u8 value) {    // ECM 1.2, 6.3; CDC 1.2, 6.3.3: network connection, connection speed change
    Notice *x = &lan.notices[lan.notice_count++]; memset(x, 0, sizeof *x);
    x->when = when; x->n = 8; x->b[0] = 0xA1; x->b[1] = kind; x->b[2] = value;
    if (kind == 0x2A) { x->n = 16; x->b[6] = 8; for (int i = 0; i < 2; i++) { x->b[8 + 4 * i] = 0x00; x->b[9 + 4 * i] = 0xE1; x->b[10 + 4 * i] = 0xF5; x->b[11 + 4 * i] = 0x05; } }   // 100 Mbit/s
}
static bool link_up() { return lan.cable && now >= lan.link_at; }
static void about_link(ns when, u8 up) {            // CDC 1.2, 6.3.3: the speed right after the link. speed_first: an adapter that has it the other way round
    if (lan.tells_speed && lan.speed_first) notice(when, 0x2A, 0);
    if (lan.tells_link) notice(when, 0, up);
    if (lan.tells_speed && !lan.speed_first) notice(when, 0x2A, 0);
}
static void lan_reset(Dev *) { lan.setting = lan.filter = lan.pid_in = lan.pid_out = lan.pid_notice = lan.first = lan.count = lan.sent = lan.have = lan.notice_count = lan.notice_at = 0; lan.halted = lan.out_halted = false; }
static bool lan_request(Dev *d) {
    u8 *a = d->ask; int value = a[2] | a[3] << 8, index = a[4] | a[5] << 8;
    bool ecm = d->configured == 2;
    if (a[0] == 0x80 && a[1] == 6 && a[3] == 2) {
        if (a[2] >= d->device[17]) refuse(d);
        else if (d->device == ax88179_device) to_host(d, ax88179_config, 39);
        else if (a[2] == 0) to_host(d, rtl_own_way, 39);
        else to_host(d, lan.own, 80);
        return true;
    }
    if (a[0] == 0x80 && a[1] == 6 && a[3] == 3) {
        u8 s[64] = { 4, 3, 9, 4 }; const char *t = a[2] == 3 ? mac_text : "text";
        if (a[2]) { s[0] = 2 + 2 * strlen(t); for (int i = 0; t[i]; i++) { s[2 + 2 * i] = t[i]; s[3 + 2 * i] = 0; } }
        rule(!a[2] || index == 0x409, "a string in a language that the device does not have (USB 9.6.7)");
        to_host(d, s, s[0]); return true;
    }
    if (a[0] == 0 && a[1] == 9) {
        if (value > d->device[17]) { refuse(d); return true; }
        lan_reset(d); d->configured = value;
        lan.link_at = now + lan.link_after;
        return true;
    }
    if (a[0] == 1 && a[1] == 11) {                  // SET_INTERFACE: setting 0 has no endpoints, setting 1 has the two (ECM 1.2, 3.3)
        if (!ecm || index != 1 || value > 1 || lan.refuse_setting) { refuse(d); return true; }
        lan.setting = value; lan.pid_in = lan.pid_out = DATA0; lan.halted = lan.out_halted = false;      // USB 9.1.1.5: the toggles begin again
        lan.filter = lan.have = lan.count = lan.sent = lan.notice_count = lan.notice_at = 0;       // ECM 1.2, 3.3: no filters, empty buffers, and it says how the link is
        if (value) { about_link(now + 5 * MS, lan.cable && lan.link_at <= now + 5 * MS); if (lan.cable && lan.link_at > now + 5 * MS) about_link(lan.link_at, 1); }
        return true;
    }
    if (a[0] == 0x21 && a[1] == 0x43) {             // SET_ETHERNET_PACKET_FILTER, ECM 1.2, 6.2.4: to the interface that talks
        if (!ecm || index != 0 || lan.refuse_filter) refuse(d); else lan.filter = value;
        return true;
    }
    if (a[0] == 2 && a[1] == 1 && value == 0 && index == 0x81 && ecm) { lan.halted = false; lan.pid_in = DATA0; return true; }
    if (a[0] == 2 && a[1] == 1 && value == 0 && index == 0x02 && ecm) { lan.out_halted = false; lan.pid_out = DATA0; return true; }
    return false;
}
static Answer lan_in(Dev *d, int ep) {
    int size = ch.character & 0x7FF, type = ch.character >> 18 & 3; Answer a = answer(DATA);
    if (ep == 3 && d->configured == 2) {
        rule(type == INTERRUPT, "an interrupt endpoint is asked as if it were another kind");
        rule(size == 16, "the packet size of the interrupt endpoint is not the one in its descriptor");
        Notice *x = &lan.notices[lan.notice_at];
        if (lan.notice_at == lan.notice_count || now < x->when) return answer(NAKS);
        a.pid = lan.pid_notice; a.n = x->n; memcpy(a.data, x->b, x->n); return a;
    }
    if (ep != 1 || d->configured != 2 || lan.setting != 1) return answer(NONE);
    rule(type == BULK, "a bulk endpoint is asked as if it were another kind");
    rule(size == lan.bulk, "the packet size of the bulk endpoint is not the one in its descriptor");
    Frame *f = &lan.queue[lan.first];
    if (lan.halt_at && lan.replies >= lan.halt_at) { lan.halt_at = 0; lan.halted = true; }
    if (lan.halted) return answer(STALLS);          // until CLEAR_FEATURE, USB 9.4.5
    if (!lan.count || now < f->when || (now >= lan.in_busy_from && now < lan.in_busy_until)) return answer(NAKS);
    if (lan.flip_in && lan.replies >= lan.flip_in) { lan.flip_in = 0; lan.pid_in = DATA1 - lan.pid_in; }
    a.pid = lan.pid_in; a.n = f->n - lan.sent; if (a.n > lan.bulk) a.n = lan.bulk;     // after a last packet that is full: one of 0 byte (ECM 1.2, 3.3.1)
    memcpy(a.data, f->b + lan.sent, a.n); return a;
}
static void lan_ack(Dev *, int ep) {
    if (ep == 3) { lan.pid_notice = DATA1 - lan.pid_notice; lan.notice_at++; return; }
    int n = lan.queue[lan.first].n - lan.sent; if (n > lan.bulk) n = lan.bulk;
    lan.pid_in = DATA1 - lan.pid_in; lan.sent += n;
    if (n < lan.bulk) { lan.first = (lan.first + 1) % 40; lan.count--; lan.sent = 0; }
}
static void frame_came(const u8 *f, int n) {        // over the LAN cable to the other end, and its answer comes back
    if (!whole(f, n, far_end, false)) { lan.bad++; return; }
    if (!link_up()) { lan.dropped++; return; }
    lan.good++;
    if (lan.count == 40) return;
    Frame *r = &lan.queue[(lan.first + lan.count++) % 40]; lan.replies++;
    r->when = now + 50 * US + lan.answer_after; r->n = f[15] << 8 | f[16];
    write_frame(r->b, f + 6, far_end, f[14], r->n, r->n, true);
}
static Answer lan_out(Dev *d, int ep, int pid, const u8 *data, int n) {
    if (ep != 2 || d->configured != 2 || lan.setting != 1) return answer(NONE);
    rule((ch.character >> 18 & 3) == BULK && (int)(ch.character & 0x7FF) == lan.bulk, "the bulk OUT endpoint is used with another kind or size than its descriptor says");
    if (lan.halt_out_at && lan.good >= lan.halt_out_at) { lan.halt_out_at = 0; lan.out_halted = true; }
    if (lan.out_halted) return answer(STALLS);
    if (now < lan.no_room || (now >= lan.out_busy_from && now < lan.out_busy_until)) return answer(NAKS);
    if (lan.flip_out && lan.good >= lan.flip_out) { lan.flip_out = 0; lan.pid_out = DATA1 - lan.pid_out; }
    if (pid != lan.pid_out) { lan.twice++; return answer(ACK); }       // USB 8.6.4: we have it already. ACK, and forget it
    lan.pid_out = DATA1 - lan.pid_out;
    if (lan.have + n <= (int)sizeof lan.from_host) memcpy(lan.from_host + lan.have, data, n);
    lan.have += n;
    if (n < lan.bulk) { if (!n) lan.zero_packets++; frame_came(lan.from_host, lan.have); lan.have = 0; }
    if (lan.small) { lan.no_room = now + 100 * US; return answer(d->speed == HIGH ? NYET : ACK); }       // USB 8.5.1: NYET exists at high speed only
    return answer(ACK);
}

static Dev *adapter(const u8 *device = rtl8153_device, int speed = HIGH) {
    Dev *d = make("LAN adapter", speed, false, device, rtl_ecm, 80);
    d->reset = lan_reset; d->request = lan_request; d->ep_in = lan_in; d->ep_ack = lan_ack; d->ep_out = lan_out;
    lan.cable = lan.tells_link = lan.tells_speed = true; lan.link_after = 20 * MS; lan.bulk = speed == HIGH ? 512 : 64;
    memcpy(lan.own, rtl_ecm, 80);
    if (speed != HIGH) for (int i = 0; i + 1 < 80; i += lan.own[i]) if (lan.own[i + 1] == 5 && lan.own[i + 3] == 2) { lan.own[i + 4] = 64; lan.own[i + 5] = 0; }      // USB 5.8.3: 64 at most
    return root = d;
}
