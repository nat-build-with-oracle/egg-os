// A model of the USB of a Raspberry Pi 3: the host controller (DWC2), hubs with a transaction translator (TT), and keyboards.
// The REAL programs/usb.h and programs/19-keyboard.c are compiled into it, unchanged. Time is virtual: nothing here waits.
// With -DLAN it is programs/net-usb.h and a USB LAN adapter instead: ../lan/adapter.h. The controller is the same one
//
// QEMU has no low speed devices behind a high speed hub and no split transactions. This model has them, and it is strict:
//   - what is wrong on the wire gets the answer that a real hub or device would give: none, NYET, STALL, or data that is lost
//   - what a hub may tolerate, but the specification forbids to the host, is counted by rule()
// Where the rules come from. "USB 8.4.2" = Universal Serial Bus Specification 2.0, that section (usb.org).
//   "dwc2" = what the driver of Linux (drivers/usb/dwc2, 6.12) relies on: facts only, no code from there.
// What no document at hand says is marked ASSUMED. It is a model: a real board has the last word
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef LAN
#include "../lan/program.h"
#else
#define main program
#include "19-keyboard.c"                           // its pi.h and screen.h are the ones in this folder; see check.py
#undef main
static u8 *const near = (u8 *)dma;                 // a bus address has only the low 30 bits: this tells the others
static bool ours(u8 *p, u32) { return p >= near && p < near + sizeof dma; }
#endif
enum { BULK = 2 };

// ---- time, in nanoseconds

typedef unsigned long long ns;
static const ns US = 1000, MS = 1000000, NEVER = ~0ull, UFRAME = 125 * US;
static ns now, end_of_case = NEVER, next_event = NEVER;
static ns clock_begin = 5000 * MS;                  // what the system timer shows when the program begins
struct Event { ns at; void (*run)(void *, int); void *who; int n; };
static Event events[2000]; static int event_count;
static void finish();

static void at(ns when, void (*run)(void *, int), void *who = 0, int n = 0) {
    if (event_count == 2000) { printf("model: too many events\n"); exit(2); }
    events[event_count++] = { when, run, who, n };
    if (when < next_event) next_event = when;
}
static void pass(ns step) {                         // the time goes on, and what is due happens
    ns until = now + step;
    while (next_event <= until) {
        int first = 0;
        for (int i = 1; i < event_count; i++) if (events[i].at < events[first].at) first = i;
        Event e = events[first];
        for (int i = first; i < event_count - 1; i++) events[i] = events[i + 1];    // what was asked for first comes first
        event_count--;
        next_event = NEVER;
        for (int i = 0; i < event_count; i++) if (events[i].at < next_event) next_event = events[i].at;
        if (e.at > now) now = e.at;
        e.run(e.who, e.n);
    }
    now = until;
    if (now >= end_of_case) finish();
}
static u32 mail;                                    // the last word that went to the firmware
static u32 micros(void) { pass(150); return (clock_begin + now) / US; }     // one look at a register of the chip: about 150 ns
static void rest(u32 us) { pass(us * US); }

// ---- what the test sees

static char said[20000]; static int said_count;
static void put(char c) { if (said_count < 19999) said[said_count++] = c; }
static char broken[2000]; static int broken_count;
static void rule(bool kept, const char *what) {     // the host may not do this, even when it would work today
    if (kept) return;
    broken_count++;
    if (!strstr(broken, what) && strlen(broken) + strlen(what) < 1900) { if (*broken) strcat(broken, "; "); strcat(broken, what); }
}

enum {                                              // the registers of the DWC2 (dwc2, hw.h), under names that no program uses
    R_AHB = USB + 0x008, R_CONFIG = USB + 0x00C, R_RESET = USB + 0x010, R_RXSIZE = USB + 0x024, R_TXSIZE = USB + 0x028, R_PERIODIC = USB + 0x100,
    R_HOST = USB + 0x400, R_FRAME = USB + 0x408, R_PORT = USB + 0x440, R_CLOCKS = USB + 0xE00, R_CHANNELS = USB + 0x500 };

static struct Inject {                              // what goes wrong on purpose: how many times it still has to happen
    int lose_ss_control, lose_ss_interrupt;         // the start split does not reach the hub
    int lose_cs_control, lose_cs_data;              // the hub answers a complete split, and the host does not hear it: control data, or a report
    int lose_cs_token;                              // the hub does not hear a complete split, control
    int lose_cs_in;                                 // the same, only where the device answers with data or a receipt
    int silent_nyet;                                // the controller halts at a NYET and gives no reason. Seen on the chip of the Pi (dwc_otg, dwc_otg_fiq_fsm.c)
    int hide_mdata;                                 // HCTSIZ does not show that the data was only the first part
    int lose_from;                                  // the first report that this happens to: 1, 2, ...
    int late_count; ns late;                        // the TT begins an interrupt transaction later than it could
    int late_control_count; ns late_control;
    int lose_control;                               // no split: the answer of the device does not reach the host
} inject;
static struct Count { int starts, completes, nyet, mdata, err, aborted, cleared; } count;

// ---- devices

enum Kind { NONE, ACK, NAKS, STALLS, NYET, DATA, ERRS };        // what comes back. NONE: silence, ERRS: the ERR handshake of a hub
enum { MDATA = 1 };                                 // the PID numbers of HCTSIZ: DATA0 = 0, MDATA = 1, DATA1 = 2, SETUP = 3
struct Answer { Kind kind; int pid, n; u8 data[512]; };
static Answer answer(Kind k) { Answer a; memset(&a, 0, sizeof a); a.kind = k; return a; }

struct Report { ns when; u8 b[8]; };
struct Dev;
struct HubPort { Dev *dev; bool power, on, reset, c_connect, c_reset; };
struct Pipe { bool busy; int state, addr, ep, port, pid, in, type, x, n; bool low; u8 data[64]; Answer a; };       // a control transaction in the TT
struct Periodic { bool busy, answered; int addr, ep, port, x, last_cs, last_failed; bool low; Answer part[2]; int in_frame[2]; };

struct Dev {
    const char *name; int speed; bool hub;
    const u8 *device, *config; int config_size;
    // how it stands
    Dev *parent; int port;
    int addr, configured; ns ready;                 // before "ready" it does not answer
    u8 ask[8]; u8 out[256]; int out_n, out_at, pid; int stage;      // endpoint 0. stage 0: nothing, 1: data to the host, 2: status to the host, 3: status from the host, 4: refused
    int toggle; bool halted, boot;
    ns nak_until, nak_for;                          // injected: after each SETUP it says NAK for so long
    int bad_control, bad_report;                    // injected: so many answers, or reports, come out broken
    bool refuse_idle; int stall_at;                 // stall_at: before this report the interrupt endpoint halts, once
    // a hub
    HubPort ports[8]; int port_count;
    Pipe pipe[2]; Periodic periodic[8]; ns bus_free;
    // a device of another kind brings its own: requests, and endpoints other than 0
    void (*reset)(Dev *); bool (*request)(Dev *);
    Answer (*ep_in)(Dev *, int); void (*ep_ack)(Dev *, int); Answer (*ep_out)(Dev *, int, int, const u8 *, int);
    // a keyboard
    Report reports[200]; int report_count, report_at; ns first_poll;
};

static const u8 high_hub_device[18] = { 18, 1, 0x00, 2, 9, 0, 1, 64, 0x01, 0xE6, 0x02, 0, 0, 1, 0, 0, 0, 1 };
static const u8 full_hub_device[18] = { 18, 1, 0x10, 1, 9, 0, 0, 64, 0x01, 0xE6, 0x01, 0, 0, 1, 0, 0, 0, 1 };
static const u8 low_keys_device[18] = { 18, 1, 0x10, 1, 0, 0, 0, 8, 0x01, 0xE6, 0x10, 0, 0, 1, 0, 0, 0, 1 };
static const u8 full_keys_device[18] = { 18, 1, 0x10, 1, 0, 0, 0, 64, 0x01, 0xE6, 0x11, 0, 0, 1, 0, 0, 0, 1 };
static const u8 high_hub_config[25] = { 9, 2, 25, 0, 1, 1, 0, 0xE0, 50,  9, 4, 0, 0, 1, 9, 0, 0, 0,  7, 5, 0x81, 3, 1, 0, 12 };
static const u8 full_hub_config[25] = { 9, 2, 25, 0, 1, 1, 0, 0xE0, 50,  9, 4, 0, 0, 1, 9, 0, 0, 0,  7, 5, 0x81, 3, 1, 0, 255 };
static const u8 keys_config[34] = { 9, 2, 34, 0, 1, 1, 0, 0xA0, 50,  9, 4, 0, 0, 1, 3, 1, 1, 0,  9, 0x21, 0x10, 1, 0, 1, 0x22, 63, 0,  7, 5, 0x81, 3, 8, 0, 10 };
// two interfaces: first one that is no boot keyboard, then the keyboard, at endpoint 2
static const u8 two_config[59] = { 9, 2, 59, 0, 2, 1, 0, 0xA0, 50,
    9, 4, 0, 0, 1, 3, 0, 0, 0,  9, 0x21, 0x10, 1, 0, 1, 0x22, 40, 0,  7, 5, 0x81, 3, 4, 0, 10,
    9, 4, 1, 0, 1, 3, 1, 1, 0,  9, 0x21, 0x10, 1, 0, 1, 0x22, 63, 0,  7, 5, 0x82, 3, 8, 0, 10 };

static Dev devs[8]; static int dev_count;
static Dev *root, *kbd;                             // what is plugged into the board, and the keyboard of the case
static Dev *make(const char *name, int speed, bool hub, const u8 *device, const u8 *config, int size) {
    Dev *d = &devs[dev_count++];
    d->name = name; d->speed = speed; d->hub = hub; d->device = device; d->config = config; d->config_size = size; d->port_count = 4;
    return d;
}
static Dev *high_hub() { return make("high speed hub", HIGH, true, high_hub_device, high_hub_config, 25); }
static Dev *full_hub() { return make("full speed hub", FULL, true, full_hub_device, full_hub_config, 25); }
static Dev *low_keys() { return make("low speed keyboard", LOW, false, low_keys_device, keys_config, 34); }
static Dev *full_keys() { return make("full speed keyboard", FULL, false, full_keys_device, keys_config, 34); }

static void bus_reset(Dev *d) {                     // USB 9.1.1.3: address 0, not configured
    d->addr = d->configured = d->stage = d->toggle = 0; d->halted = d->boot = false;
    d->ready = now + 10 * MS;                       // USB 7.1.7.5, TRSTRCY: the host gives it 10 ms after a reset
    for (int i = 0; i < 8; i++) { Dev *there = d->ports[i].dev; memset(&d->ports[i], 0, sizeof d->ports[i]); d->ports[i].dev = there; }
    memset(d->pipe, 0, sizeof d->pipe); memset(d->periodic, 0, sizeof d->periodic); d->bus_free = 0;
    if (d->reset) d->reset(d);
}

static void port_good(void *hub, int p) { HubPort *q = &((Dev *)hub)->ports[p]; q->power = true; if (q->dev) q->c_connect = true; }
static void port_reset_done(void *hub, int p) {     // USB 11.24.2.7.1.3: the port is enabled when the reset ends
    HubPort *q = &((Dev *)hub)->ports[p];
    if (!q->reset) return;
    q->reset = false; q->c_reset = true;
    if (q->dev) { q->on = true; bus_reset(q->dev); }
}
static void refuse(Dev *d) { d->stage = 4; }
static void to_host(Dev *d, const u8 *data, int n) {
    int asked = d->ask[6] | d->ask[7] << 8;
    if (n > asked) n = asked;
    memcpy(d->out, data, n); d->out_n = n; d->out_at = 0; d->stage = 1;
}
static void hub_request(Dev *d) {
    u8 *a = d->ask; int value = a[2] | a[3] << 8, index = a[4] | a[5] << 8;
    if (!d->configured) { rule(false, "a hub request before SET_CONFIGURATION (USB 11.24.2)"); refuse(d); return; }
    if (a[0] == 0xA0 && a[1] == 6 && a[3] == 0x29) {            // USB 11.23.2.1. 50: the power is good after 100 ms
        u8 h[9] = { 9, 0x29, (u8)d->port_count, 0, 0, 50, 50, 0, 0xFF }; to_host(d, h, 9); return;
    }
    if (a[0] == 0x23 && a[1] == 8) {                // CLEAR_TT_BUFFER, USB 11.24.2.3
        if (index != 1) { refuse(d); return; }      // one TT for all ports: the index is 1
        rule(!(value >> 13 & 3) && !(value >> 11 & 3), "CLEAR_TT_BUFFER: not the type of endpoint 0, or a reserved bit (USB Table 11-18)");
        // The direction counts, too. For endpoint 0 the text leaves open whether one request empties both; Linux (hub.c) sends one for each, so we are strict
        for (int i = 0; i < 2; i++) if (d->pipe[i].addr == (value >> 4 & 127) && d->pipe[i].ep == (value & 15) && d->pipe[i].in == (value >> 15 & 1)) { d->pipe[i].state = 0; d->pipe[i].busy = false; }
        count.cleared++; d->stage = 2; return;
    }
    if (index < 1 || index > d->port_count) { refuse(d); return; }
    HubPort *p = &d->ports[index];
    if (a[0] == 0xA3 && a[1] == 0) {                // GET_STATUS, USB 11.24.2.7
        bool there = p->dev && p->power;
        u8 s[4] = { (u8)(there | p->on << 1 | p->reset << 4), (u8)(p->power | (there && p->dev->speed == LOW) << 1 | (p->on && p->dev && p->dev->speed == HIGH) << 2),
            (u8)(p->c_connect | p->c_reset << 4), 0 };
        to_host(d, s, 4); return;
    }
    if (a[0] == 0x23 && a[1] == 3 && value == 8) { at(now + 60 * MS, port_good, d, index); d->stage = 2; return; }
    if (a[0] == 0x23 && a[1] == 3 && value == 4) {  // reset the port. USB 7.1.7.5: a hub drives it 10 to 20 ms
        p->reset = true; p->on = false; at(now + 15 * MS, port_reset_done, d, index); d->stage = 2; return;
    }
    if (a[0] == 0x23 && a[1] == 1) {
        if (value == 1) p->on = false;
        if (value == 16) p->c_connect = false;
        if (value == 20) p->c_reset = false;
        d->stage = 2; return;
    }
    refuse(d);
}
static void asked(Dev *d) {                         // a SETUP packet has come: USB 9.4
    u8 *a = d->ask; int value = a[2] | a[3] << 8;
    d->pid = DATA1; d->stage = 2;                   // USB 8.5.3: data and status begin with DATA1
    d->nak_until = d->nak_for ? now + d->nak_for : 0;
    if (d->request && d->request(d)) return;
    if (a[0] == 0x80 && a[1] == 6) {
        if (a[3] == 1) to_host(d, d->device, 18);
        else if (a[3] == 2) to_host(d, d->config, d->config_size);
        else refuse(d);
    } else if (a[0] == 0 && a[1] == 5) return;      // SET_ADDRESS: it counts after the status stage
    else if (a[0] == 0 && a[1] == 9) { if (value == d->config[5]) { d->configured = value; d->toggle = DATA0; d->halted = false; } else refuse(d); }
    else if (a[0] == 2 && a[1] == 1 && value == 0) { d->halted = false; d->toggle = DATA0; }     // USB 9.4.5: the toggle begins again
    else if (a[0] & 0x20 && d->hub) hub_request(d);
    else if (a[0] == 0x21 && a[1] == 11 && d->configured) d->boot = !value;         // HID 1.11, 7.2.6: SET_PROTOCOL
    else if (a[0] == 0x21 && a[1] == 10 && d->configured) { if (d->refuse_idle) refuse(d); }
    else refuse(d);
}

static Answer dev_in(Dev *d, int ep) {              // an IN token. Nothing changes before the ACK
    Answer a = answer(DATA);
    if (!ep) {
        if (d->stage != 1 && d->stage != 2) return answer(STALLS);
        if (now < d->nak_until) return answer(NAKS);
        a.pid = d->pid;
        if (d->stage == 1) {
            int size = d->device[7]; a.n = d->out_n - d->out_at; if (a.n > size) a.n = size;
            memcpy(a.data, d->out + d->out_at, a.n);
        }
        return a;
    }
    if (d->ep_in) return d->ep_in(d, ep);
    if (!d->configured || ep != (d->config_size == 59 ? 2 : 1)) return answer(NONE);
    if (d->halted) return answer(STALLS);
    a.pid = d->toggle;
    if (d->hub) {
        for (int p = 1; p <= d->port_count; p++) if (d->ports[p].c_connect || d->ports[p].c_reset) a.data[0] |= 1 << p;
        a.n = 1; if (!a.data[0]) return answer(NAKS);
        return a;
    }
    if (!d->first_poll) d->first_poll = now;        // the times of the reports count from here
    if (d->stall_at && d->report_at == d->stall_at) { d->stall_at = 0; d->halted = true; return answer(STALLS); }
    if (d->report_at == d->report_count || now < d->first_poll + d->reports[d->report_at].when) return answer(NAKS);
    a.n = 8; memcpy(a.data, d->reports[d->report_at].b, 8);
    if (!d->boot) { memmove(a.data + 1, a.data, 7); a.data[0] = 1; }         // not in the boot protocol: another layout
    return a;
}
static void dev_ack(Dev *d, int ep) {               // the device hears that its data has arrived
    if (ep && d->ep_ack) { d->ep_ack(d, ep); return; }
    if (ep) {
        d->toggle = DATA1 - d->toggle;
        if (!d->hub) d->report_at++;
        return;
    }
    if (d->stage == 1) { d->out_at += d->out_n - d->out_at > d->device[7] ? d->device[7] : d->out_n - d->out_at; d->pid = DATA1 - d->pid; return; }
    if (d->stage == 2) {                            // the end of a request
        d->stage = 0;
        if (d->ask[0] == 0 && d->ask[1] == 5) { d->addr = d->ask[2]; d->ready = now + 2 * MS; }     // USB 9.2.6.3: 2 ms until the new address counts
    }
}
static Answer dev_out(Dev *d, int ep, int pid, const u8 *data, int n) {
    if (ep) return d->ep_out ? d->ep_out(d, ep, pid, data, n) : answer(NONE);
    if (pid == SETUP) {                             // USB 8.5.3: 8 byte, and a device may not refuse it
        if (n != 8) return answer(NONE);
        memcpy(d->ask, data, 8); asked(d); return answer(ACK);
    }
    if (d->stage != 1 && d->stage != 3) return answer(STALLS);
    if (now < d->nak_until) return answer(NAKS);
    if (pid != DATA1 || n) return answer(STALLS);   // the status stage is an empty DATA1
    d->stage = 3; return answer(ACK);
}

// ---- who hears a token? Everything between has to be switched on, and the speed has to be right

static bool awake(Dev *d) { return d && now >= d->ready; }
static Dev *behind(Dev *hub, int port, int addr, bool low) {    // on the full/low speed side, below this port
    HubPort *p = &hub->ports[port];
    if (!p->on || !p->dev || p->reset) return 0;
    Dev *d = p->dev;
    if (d->speed == HIGH) return 0;
    if (d->addr == addr) return awake(d) && (d->speed == LOW) == low ? d : 0;          // USB 8.6.5: low speed data for low speed devices only
    if (d->hub && d->configured) for (int i = 1; i <= d->port_count; i++) if (Dev *f = behind(d, i, addr, low)) return f;
    return 0;
}
static bool board_port_on; static ns frames_from;    // the port of the board is enabled; since when frames are counted
static Dev *on_the_wire(int addr, bool low) {       // a token without a split
    if (!root || !board_port_on) return 0;
    if (root->addr == addr) return awake(root) && (root->speed == LOW) == low ? root : 0;
    if (!root->hub || !root->configured || root->speed == HIGH) return 0;    // high speed: all our devices behind it are slow and hear nothing
    for (int i = 1; i <= root->port_count; i++) if (Dev *f = behind(root, i, addr, low)) return f;
    return 0;
}

// ---- the transaction translator: USB 11.14 to 11.20

static bool high() { return root && root->speed == HIGH; }
static ns frame_length() { return high() ? UFRAME : MS; }       // USB 8.4.3.1: a microframe is 125 us
static int frame_of(ns t) { return (t - frames_from) / frame_length(); }
static ns frame_begin(int f) { return frames_from + (ns)f * frame_length(); }
static ns frame_end_1ms(ns t) { return frames_from + ((t - frames_from) / MS + 1) * MS; }

// How long it takes on the slow side. USB 5.11.3, with the bits that are stuffed in at worst
static ns slow_time(bool low, bool in, int n) {
    double bits = (int)(3.167 + 7.0 / 6 * 8 * n);
    return low ? (in ? 64060 + 676.67 * bits : 64107 + 667.0 * bits) : 9107 + 83.54 * bits;
}
static Answer slow_transaction(Dev *hub, int port, int addr, int ep, bool low, bool in, int pid, const u8 *data, int n, int type) {
    Dev *d = behind(hub, port, addr, low);
    if (!d) return answer(NONE);
    if (in) {
        Answer a = dev_in(d, ep);
        int *bad = type == INTERRUPT ? &d->bad_report : &d->bad_control;
        if (*bad && a.kind == DATA) {               // the CRC is wrong: no ACK, so the device keeps it
            --*bad; if (type != INTERRUPT) return answer(NONE);
            a.kind = ERRS;                          // the data did come, and it takes its time
        }
        return a;
    }
    if (d->bad_control) { d->bad_control--; return answer(NONE); }
    return dev_out(d, ep, pid, data, n);
}

static void pipe_begin(void *hub, int i);
static void pipe_ready(void *hub, int i) { Pipe *p = &((Dev *)hub)->pipe[i]; if (p->busy) { p->busy = false; p->state = 2; } }
static void pipe_begin(void *who, int i) {          // the hub carries out a control transaction. States: 0 free or old, 1 pending, 2 ready
    Dev *hub = (Dev *)who; Pipe *p = &hub->pipe[i];
    if (!p->busy) return;
    ns t = now;
    if (hub->bus_free > t) t = hub->bus_free;
    ns longest = slow_time(p->low, p->in, p->in ? 64 : p->n);
    if (p->low && p->in) longest = slow_time(true, true, 8);
    if (t + longest + 5 * US > frame_end_1ms(t)) t = frame_end_1ms(t) + 2 * US;        // USB 11.3, 11.17.3: not over the end of a frame
    if (t > now) { at(t, pipe_begin, hub, i); return; }
    ns took = 0;
    for (int tries = 0; tries < 3; tries++) {       // USB 11.17.1: the hub itself tries three times, and then it says STALL
        p->a = slow_transaction(hub, p->port, p->addr, p->ep, p->low, p->in, p->pid, p->data, p->n, CONTROL);
        took += slow_time(p->low, p->in, p->in ? p->a.n : p->n);
        if (p->a.kind != NONE) break;
    }
    if (p->a.kind == NONE) p->a = answer(STALLS);
    if (p->a.kind == DATA) dev_ack(behind(hub, p->port, p->addr, p->low), p->ep);       // the hub says ACK, long before the host sees the data
    hub->bus_free = now + took;
    at(now + took, pipe_ready, hub, i);
}
static Answer start_control(Dev *hub, int port, int addr, int ep, bool low, bool in, int pid, const u8 *data, int n) {
    int free = -1;                                  // USB 11.17.1, Figure 11-47
    for (int i = 0; i < 2; i++) {
        Pipe *p = &hub->pipe[i];
        if (p->addr == addr && p->ep == ep && p->x) {
            if (p->state == 1 || p->state == 2) return answer(ACK);          // "Is_old_SS": it already has one of this endpoint. ACK, and the new one is ignored
            free = i; break;
        }
        if (!p->state && free < 0) free = i;
    }
    if (free < 0) return answer(NAKS);              // no room
    Pipe *p = &hub->pipe[free];
    p->x = 1; p->busy = true; p->state = 1; p->addr = addr; p->ep = ep; p->port = port; p->low = low; p->in = in; p->pid = pid; p->n = n;
    memcpy(p->data, data, n);
    ns late = 0; if (inject.late_control_count) { inject.late_control_count--; late = inject.late_control; }
    at(now + 2 * US + late, pipe_begin, hub, free);
    return answer(ACK);
}
static Answer complete_control(Dev *hub, int port, int addr, int ep, bool in) {
    for (int i = 0; i < 2; i++) {
        Pipe *p = &hub->pipe[i];
        if (!p->x || p->addr != addr || p->ep != ep || p->in != in) continue;       // USB appendix B, Match_split_state: the direction counts, the port does not
        rule(p->port == port, "a complete split names another port than its start split (USB 8.4.2.3)");
        if (p->state == 1) return answer(NYET);
        p->state = 0; return p->a;                  // ready becomes old: the same answer again, until a new start split
    }
    return answer(STALLS);                          // USB 11.17.1: "no match" is a protocol violation
}

static void periodic_begin(void *who, int i) {      // the hub asks the interrupt endpoint
    Dev *hub = (Dev *)who; Periodic *p = &hub->periodic[i];
    if (!p->busy) return;
    if (hub->bus_free > now) { at(hub->bus_free, periodic_begin, hub, i); return; }
    if (now >= frame_begin(p->x + 4)) { count.aborted++; return; }           // USB 11.18.6.2: too late, it is dropped
    Answer a = slow_transaction(hub, p->port, p->addr, p->ep, p->low, true, 0, 0, 0, INTERRUPT);
    ns begin = now, end = now + slow_time(p->low, true, a.n);
    hub->bus_free = end;
    if (end >= frame_begin(p->x + 4) || end > frame_end_1ms(begin)) { count.aborted++; return; }        // USB 11.18.6.1: stopped, no ACK for the device
    if (a.kind == DATA) dev_ack(behind(hub, p->port, p->addr, p->low), p->ep);
    if (a.kind == NONE) a = answer(ERRS);           // USB 11.20: no second try for interrupt endpoints
    int f = frame_of(end), k = 0;
    if (a.n && frame_of(begin) != f) {              // USB 11.18.5: over the edge of a microframe the data comes in two parts; if the CRC is wrong, MDATA and then ERR (11.20.4)
        ns header = p->low ? 37 * US : 5 * US, one = p->low ? 5400 : 670, edge = frame_begin(f) - begin;
        k = edge > header ? (edge - header) / one : 0;
        if (k > a.n + 2) k = a.n + 2;
        k = k > 2 ? k - 2 : 0;                      // the last two could be the CRC: they come with the second part
        if (k) { p->part[0] = answer(DATA); p->part[0].pid = MDATA; p->part[0].n = k; memcpy(p->part[0].data, a.data, k); p->in_frame[0] = f - 1; }
        memmove(a.data, a.data + k, 64 - k); a.n -= k;
    }
    p->part[1] = a; p->in_frame[1] = f;
}
static void start_periodic(Dev *hub, int port, int addr, int ep, bool low) {
    int x = frame_of(now), free = 0;
    rule(x % 8 != 6, "a start split in microframe 6 (USB 11.18.4, 1)");
    for (int i = 0; i < 8; i++) if (!hub->periodic[i].busy || hub->periodic[i].x + 8 < x) free = i;
    Periodic *p = &hub->periodic[free];
    memset(p, 0, sizeof *p);
    p->busy = true; p->addr = addr; p->ep = ep; p->port = port; p->low = low; p->x = x; p->in_frame[0] = p->in_frame[1] = -9;
    ns late = 0; if (inject.late_count) { inject.late_count--; late = inject.late; }
    at(frame_begin(x + 1) + US + late, periodic_begin, hub, free);           // USB 11.18.7: not before the next microframe
}
static Answer complete_periodic(Dev *hub, int port, int addr, int ep, bool low, bool again) {
    int m = frame_of(now); Periodic *p = 0;
    for (int i = 0; i < 8; i++) {
        Periodic *q = &hub->periodic[i];
        if (q->busy && q->addr == addr && q->ep == ep && q->port == port && q->low == low && (!p || q->x > p->x)) p = q;
    }
    if (!p) return answer(NYET);                    // USB 11.18.8, 4: nothing known
    if (!again) {
        rule(m >= p->x + 2 && m <= p->x + 4, "a complete split outside the second to fourth microframe after its start split (USB 11.18.4, 3b)");
        rule(m != p->last_cs, "two complete splits in one microframe (USB 11.18.4, 3)");
    }
    p->last_cs = m;
    for (int i = 0; i < 2; i++) if (p->in_frame[i] == m - 1) return p->part[i];        // USB 11.18.7: only what the microframe before has brought
    return answer(NYET);
}

// ---- the host controller

struct Channel { u32 character, split, happened, size, memory; bool busy; int id; u32 total, sent; };      // total, sent: of an OUT
static Channel channels[8], *which = channels;      // the one that a register or an event is about
#define ch (*which)
static u32 core_reset_until, ahb, config, host, rxsize, txsize, periodic_size, port_bits;
static bool powered; static ns reset_from, host_from, flush_until;
enum { TOO_LONG = 256, MISSED_FRAME = 512, WRONG_TOGGLE = 1024, TRANS_ERROR = 128 };       // more bits of HCINT (dwc2, hw.h)

static void channel_ends(void *who, int id) { which = (Channel *)who; if (ch.busy && ch.id == (id >> 16)) { ch.busy = false; ch.happened |= (id & 0xFFFF) | HALTED; ch.character &= ~(3u << 30); } }
static void end(u32 bits, ns after) { at(now + after, channel_ends, which, ch.id << 16 | bits); }
static u8 *ram() { return near + ((int)((ch.memory - (u32)(u64)near) << 2) >> 2); }

static void begin(void *, int id);
static void again(ns after) { at(now + after, begin, which, ch.id); }
static void host_gets(const Answer &a, int size) {           // data on its way into RAM
    int asked = ch.size & 0x7FFFF, pid = ch.size >> 29 & 3;
    if (a.n > size) { end(TOO_LONG, 5 * US); return; }                      // USB 8.7.4: babble
    if (a.pid != MDATA && a.pid != pid && (ch.character >> 18 & 3) == BULK) { ch.happened |= WRONG_TOGGLE; again(5 * US); return; }
        // it says ACK, drops the packet and goes on: dwc2, hcd_intr.c only counts it. That it does not halt is ASSUMED
    if (a.pid != MDATA && a.pid != pid) { end(WRONG_TOGGLE, 5 * US); return; }        // USB 8.6: it is a packet that we already have. A split halts, without DONE (dwc_otg_hcd_intr.c)
    if (a.n > asked) { end(TOO_LONG, 5 * US); return; }
    memcpy(ram(), a.data, a.n);
    // The next PID stands in the register, as the driver of Linux reads it. After MDATA: MDATA, as its isochronous split code expects.
    // Whether the same holds for interrupt endpoints nobody says: the driver for the Pi (dwc_otg_fiq_fsm.c) looks only at the length there. So both ways are tested
    u32 packets = (ch.size >> 19 & 0x3FF) - 1;
    ch.size = (u32)(a.pid == MDATA && !inject.hide_mdata ? MDATA : DATA1 - pid) << 29 | packets << 19 | (asked - a.n);
    ch.memory += a.n;
    if (a.pid == MDATA) count.mdata++;
    if (packets && a.n == size) { ch.happened |= ACKED; again(US); return; }           // more to come. USB 5.8.3: a short packet ends it
    end(DONE | ACKED, 5 * US);
}
enum { FINE, LOST, UNHEARD };                       // a packet with data arrives; or it does not; or its ACK does not
static int wire(Dev *, int ep, bool in, int n);
static void begin(void *who, int id) {              // the packets go over the wire now
    which = (Channel *)who;
    if (!ch.busy || ch.id != id) return;
    if (!root || !board_port_on) return;            // nothing halts a channel when the port is gone
    u32 c = ch.character;
    int size = c & 0x7FF, ep = c >> 11 & 15, type = c >> 18 & 3, addr = c >> 22 & 127, pid = ch.size >> 29 & 3, n = ch.size & 0x7FFFF;
    bool in = c >> 15 & 1, low = c >> 17 & 1;
    int tries = c >> 20 & 3;                        // of a periodic split: so many tries at once after an error (dwc2, hcd.c: ec_mc)
    if (ch.split >> 31) {
        int hub_addr = ch.split >> 7 & 127, port = ch.split & 127;
        bool complete = ch.split >> 16 & 1;
        rule((ch.split >> 14 & 3) == 3, "XACTPOS is not \"all\" (dwc2, hcd.c)");
        rule(size <= (low ? 8 : 64), "a packet too long for the slow side (USB 5.5.3, 5.7.3)");
        Dev *hub = high() && awake(root) && root->addr == hub_addr && root->configured ? root : 0;       // USB 8.4.2.2: the address of the high speed hub
        complete ? count.completes++ : count.starts++;
        if (!complete && type == INTERRUPT) {       // USB 11.20.1: no handshake. The controller reports ACK all the same (dwc2, hcd_intr.c)
            if (inject.lose_ss_interrupt) inject.lose_ss_interrupt--;
            else if (hub) start_periodic(hub, port, addr, ep, low);
            end(ACKED, 3 * US); return;
        }
        if (!hub) { end(TRANS_ERROR, 5 * US); return; }         // nobody answers
        if (!complete) {
            if (inject.lose_ss_control) { inject.lose_ss_control--; end(TRANS_ERROR, 5 * US); return; }
            Answer a = start_control(hub, port, addr, ep, low, in, pid, ram(), in ? 0 : n);
            end(a.kind == ACK ? ACKED : NAKED, 3 * US); return;
        }
        if (type == CONTROL && inject.lose_cs_token) { inject.lose_cs_token--; end(TRANS_ERROR, 5 * US); return; }
        if (type == CONTROL && in && inject.lose_cs_in) { inject.lose_cs_in--; end(TRANS_ERROR, 5 * US); return; }
        Answer a; bool heard = false;
        for (int i = 0; i < (type == INTERRUPT ? tries : 1) && !heard; i++) {
            a = type == INTERRUPT ? complete_periodic(hub, port, addr, ep, low, i) : complete_control(hub, port, addr, ep, in);
            heard = true;
            if (type == CONTROL && inject.lose_cs_control && a.kind == DATA) { inject.lose_cs_control--; heard = false; }
            if (type == INTERRUPT && inject.lose_cs_data && a.kind == DATA && kbd->report_at >= inject.lose_from) { inject.lose_cs_data--; heard = false; }
        }
        if (!heard) { end(TRANS_ERROR, 5 * US); return; }
        switch (a.kind) {
        case NYET: count.nyet++; if (type == CONTROL && inject.silent_nyet) { inject.silent_nyet--; end(0, 3 * US); return; } end(NOTYET, 3 * US); return;
        case NAKS: end(NAKED, 3 * US); return;
        case STALLS: end(STALLED, 3 * US); return;
        case ERRS: count.err++; end(TRANS_ERROR, 3 * US); return;
        case ACK: end(DONE | ACKED, 3 * US); return;            // USB 11.17.1: an OUT is done
        case DATA: host_gets(a, size); return;
        default: end(TRANS_ERROR, 5 * US); return;
        }
    }
    Dev *d = on_the_wire(addr, low);
    if (!in) { n = ch.total - ch.sent; if (n > size) n = size; }
    ns took = high() ? 3 * US + n * 17 : slow_time(low, in, n < 64 ? n : 64);           // 480 Mbit/s: 17 ns for a byte
    if (!d) { end(TRANS_ERROR, took); return; }
    if (d->speed == HIGH && !ep) rule(size == 64 || !d->addr, "endpoint 0 at high speed has packets of 64 (USB 5.5.3)");
    if (!in) ch.size = (ch.size & ~0x7FFFFu) | (ch.total - ch.sent - n);     // dwc2, hcd_intr.c: the size says what was fetched from RAM, the packet count what was sent
    int fault = in ? FINE : wire(d, ep, in, n);
    if (fault == LOST) { end(TRANS_ERROR, took); return; }
    Answer a = in ? dev_in(d, ep) : dev_out(d, ep, pid, ram() + ch.sent, n);
    if (in && a.kind == DATA) fault = wire(d, ep, in, a.n);
    if (fault == LOST || (fault == UNHEARD && !in)) { end(TRANS_ERROR, took); return; }
    if (inject.lose_control && type == CONTROL) { inject.lose_control--; end(TRANS_ERROR, took); return; }
    int *bad = type == INTERRUPT ? &d->bad_report : &d->bad_control;
    if (*bad && a.kind == DATA) { --*bad; end(TRANS_ERROR, took); return; }
    if (a.kind == DATA) {
        if (a.n <= size && fault != UNHEARD) dev_ack(d, ep);            // also when it was sent before: USB 8.6.4
        host_gets(a, size); return;
    }
    if (a.kind == NAKS && type != INTERRUPT && (in || high())) { ch.happened |= NAKED; again(took + 20 * US); return; }   // DMA: the controller itself asks again (dwc2, hcd_intr.c). OUT: only at high speed, there with PING (since core 2.71a)
    if (a.kind == ACK || a.kind == NYET) {          // USB 8.5.1: NYET takes the packet, but there is no room for the next one
        u32 packets = (ch.size >> 19 & 0x3FF) - 1;
        ch.size = (pid == SETUP ? DATA1 : DATA1 - pid) << 29 | packets << 19 | (ch.size & 0x7FFFF);
        ch.sent += n; ch.happened |= a.kind == NYET ? NOTYET : ACKED;
        packets ? again(took) : end(DONE | ACKED, took);
        return;
    }
    end(a.kind == NAKS ? NAKED : a.kind == STALLS ? STALLED : TRANS_ERROR, took);
}

static void channel_write(u32 v) {
    if (v >> 30 & 1) {                              // stop: HALTED comes a moment later
        ch.character = v; ch.id = (ch.id + 1) & 0x7FFF;
        if (!ch.busy) return;                       // it had already ended
        end(0, 2 * US); return;
    }
    ch.character = v;
    if (!(v >> 31)) return;
    rule(!ch.busy, "a channel is started while it still runs (dwc2)");
    rule(!ch.happened, "old bits in HCINT when a channel starts (dwc2, hcd.c)");
    ch.total = ch.size & 0x7FFFF; ch.sent = 0;
    u32 most = v & 0x7FF; rule(most && (ch.size >> 19 & 0x3FF) == (ch.total ? (ch.total + most - 1) / most : 1), "the number of packets does not fit the size (dwc2, hcd.c)");
    rule(!(ch.memory & 3), "HCDMA is not a whole word");
    rule(ch.memory == 0xC0000000 || (ch.memory >> 30 == 3 && ours(ram(), ch.total)), "HCDMA is not a bus address of the buffer (BCM2837 peripherals, 1.2.4)");
    rule((v >> 20 & 3) != 0, "EC/MC is 0 (dwc2)");
    rule(ahb >> 5 & 1, "DMA is off");
    rule(!(ch.size & 0x7FFFF) || !(v >> 15 & 1) || (ch.size & 0x7FFFF) % (v & 0x7FF) == 0, "an IN has no room for whole packets (dwc2, hcd.c)");
    rule(rxsize + (txsize >> 16) + (periodic_size >> 16) <= 4080 && (txsize & 0xFFFF) >= rxsize && (periodic_size & 0xFFFF) >= (txsize & 0xFFFF) + (txsize >> 16),
        "the queues of the controller lie over each other (dwc2)");
    rule(!(host & 4) && !(host & 3), "HCFG: not the clock of a high speed PHY (dwc2)");
    ch.busy = true; ch.id = (ch.id + 1) & 0x7FFF;
    if (!root || !board_port_on) return;            // it never ends
    ns t = now + US;
    int f = frame_of(t);
    if (v >> 18 & 1) {                              // kinds 1 and 3 are periodic: in a frame that is odd or even, as asked; now, if this one is (dwc2, hcd.c)
        if ((u32)(f & 1) != (v >> 29 & 1)) t = frame_begin(++f) + US;
    }
    if (t + 10 * US > frame_begin(f + 1)) {         // no room before the end of this (micro)frame
        if (v >> 18 & 1) { end(MISSED_FRAME, 10 * US); return; }
        t = frame_begin(f + 1) + US;
    }
    at(t, begin, which, ch.id);
}

static void port_write_model(u32 v) {
    bool was = port_bits >> 8 & 1, is = v >> 8 & 1;
    if ((v >> 12 & 1) && !(port_bits >> 12 & 1)) {
        rule((config >> 29 & 1) && now - host_from >= 25 * MS, "the port is used before the controller is a host (dwc2: 25 ms)");
        rule(powered, "the firmware was not asked to switch the power of the controller on");
        if (root) port_bits |= 3;                   // it sees what is plugged in
    }
    port_bits &= ~(v & (1 << 1 | 1 << 3 | 1 << 5)); // cleared by writing 1 (dwc2, hw.h)
    if (v & 1 << 2) { port_bits &= ~(1u << 2); board_port_on = false; }     // writing 1 here switches the port OFF
    port_bits = (port_bits & ~(1u << 12 | 1 << 8)) | (v & (1 << 12 | 1 << 8));
    if (!was && is) { reset_from = now; board_port_on = false; port_bits &= ~(1u << 2); }
    if (was && !is) {
        rule(now - reset_from >= 49990 * US, "the reset of the port of the board is shorter than 50 ms (USB 7.1.7.5, TDRSTR)");
        if (root) {
            bus_reset(root); board_port_on = true; frames_from = now;
            port_bits = (port_bits & ~(3u << 17)) | 1 << 2 | 1 << 3 | (u32)root->speed << 17;
        }
    }
}
static u32 reg_read(u32 a) {
    pass(150);
    if (a >= R_CHANNELS && a < R_CHANNELS + 0x20 * 8) {
        which = &channels[(a - R_CHANNELS) / 0x20];
        switch (a & 0x1F) { case 0: return ch.character; case 4: return ch.split; case 8: return ch.happened; case 0x10: return ch.size; case 0x14: return ch.memory; }
    }
    switch (a) {
    case MAILBOX: return mail;                      // the firmware gives the same word back
    case MAILBOX + 0x18: case MAILBOX + 0x38: return 0;
    case R_RESET: return powered ? 1u << 31 | (now < flush_until ? core_reset_until : 0) : 0;
    case R_AHB: return ahb; case R_CONFIG: return config; case R_HOST: return host; case R_CLOCKS: return 0;
    case R_RXSIZE: return rxsize; case R_TXSIZE: return txsize; case R_PERIODIC: return periodic_size;
    // the number of the (micro)frame, 14 bits, begins somewhere; above it the time that is left (dwc2: HFNUM)
    case R_FRAME: return board_port_on && root ? 0x3A98u << 16 | ((frame_of(now) + 0x3FC0) & 0x3FFF) : 0x3FFF;
    case R_PORT: return port_bits;
    }
    printf("model: nobody knows the register %08x (read)\n", a); exit(2);
}
static void reg_write(u32 a, u32 v) {
    pass(150);
    if (a >= R_CHANNELS && a < R_CHANNELS + 0x20 * 8) {
        which = &channels[(a - R_CHANNELS) / 0x20];
        switch (a & 0x1F) {
        case 0: channel_write(v); return;
        case 4: ch.split = v; return; case 8: ch.happened &= ~v; return; case 0x10: ch.size = v; return; case 0x14: ch.memory = v; return;
        }
    }
    switch (a) {
    case MAILBOX + 0x20: {                          // the address of a message: its low 32 bits, 16 byte aligned, and channel 8 for the firmware
        mail = v;
        u64 close = (u64)near, p = (close & ~0xFFFFFFFFul) | (v & ~15u);
        if (p > close + 0x80000000ul) p -= 0x100000000ul;
        if (p + 0x80000000ul < close) p += 0x100000000ul;
        volatile u32 *m = (volatile u32 *)p;
        if ((v & 15) == 8 && m[0] >= 32 && m[2] == 0x28001 && m[5] == 3 && m[6] & 1) { powered = true; m[1] = 0x80000000; m[4] = 0x80000008; m[6] = 1; }
        return;
    }
    case R_RESET: core_reset_until = v & 0x31; flush_until = now + 10 * US; if (v & 1) { config = ahb = port_bits = 0; board_port_on = false; for (Channel &c : channels) { c.busy = false; c.character = 0; } } return;
    case R_AHB: ahb = v; return; case R_HOST: host = v; return; case R_CLOCKS: return;
    case R_CONFIG: if (v >> 29 & 1 && !(config >> 29 & 1)) host_from = now; config = v; return;
    case R_RXSIZE: rxsize = v; return; case R_TXSIZE: txsize = v; return; case R_PERIODIC: periodic_size = v; return;
    case R_PORT: port_write_model(v); return;
    }
    printf("model: nobody knows the register %08x (write)\n", a); exit(2);
}

// ---- plugging in and pulling out

static void plug(void *who, int) {                  // into the board
    root = (Dev *)who; if (port_bits >> 12 & 1) port_bits |= 3;
}
static void pull(void *, int) { root = 0; board_port_on = false; port_bits = (port_bits & ~(1u | 1 << 2)) | 1 << 3; }
static void put_in(void *who, int port) {           // into a hub
    Dev *d = (Dev *)who; HubPort *p = &d->parent->ports[port];
    d->port = port; p->dev = d; if (p->power) p->c_connect = true;
}
static void pull_out(void *who, int port) { HubPort *p = &((Dev *)who)->ports[port]; p->dev = 0; p->on = false; if (p->power) p->c_connect = true; }
static Dev *into(Dev *d, Dev *hub, int port) { d->parent = hub; put_in(d, port); return d; }

// ---- what a hand does. Times in milliseconds after the keyboard was asked for the first time

static void press(Dev *d, int ms, int modifier, int code) {     // code 0: all keys are up
    Report *r = &d->reports[d->report_count++];
    memset(r, 0, sizeof *r); r->when = ms * MS; r->b[0] = modifier; r->b[2] = code;
}
static void typed(Dev *d, int ms, const char *text) {           // one key after the other, 40 ms each
    for (; *text; text++, ms += 40) {
        char c = *text; bool big = c >= 'A' && c <= 'Z';
        press(d, ms, big || c == '!' ? 2 : 0, big ? c - 'A' + 4 : c >= 'a' && c <= 'z' ? c - 'a' + 4 : c == '0' ? 39 : c >= '1' && c <= '9' ? c - '1' + 30 : c == '!' ? 30 : c == '\n' ? 40 : 44);
        press(d, ms + 20, 0, 0);
    }
}

#ifdef LAN
#include "../lan/cases.h"
#else
#include "cases.h"
static int wire(Dev *, int, bool, int) { return FINE; }         // faults at any endpoint: only ../lan has them
static const char *left_over() { return 0; }        // which of them did not happen
#endif

static Case *running;
static bool matches(const char *want, const char *got) {        // x{2,4}: two to four times x
    while (*want) {
        int low, high, used, n = 0;
        if (want[1] == '{' && sscanf(want + 1, "{%d,%d}%n", &low, &high, &used) == 2) {
            while (*got == *want) got++, n++;
            if (n < low || n > high) return false;
            want += 1 + used; continue;
        }
        if (*want++ != *got++) return false;
    }
    return !*got;
}
static void show(const char *label, const char *s) { printf("        %s", label); for (; *s; s++) *s == '\n' ? printf("\\n") : putchar(*s); printf("\n"); }
static void once_only() {                           // a driver may try a silent device again: the line that says so counts once
    static const char line[] = "port 1.3 does not answer\n"; const int n = sizeof line - 1;
    for (char *p = said; (p = strstr(p, line)); ) if (!strncmp(p + n, line, n)) memmove(p, p + n, strlen(p + n) + 1); else p += n;
}
static void finish() {
    said[said_count] = 0; once_only();
    bool same = matches(running->want, said), left = inject.lose_ss_control || inject.lose_ss_interrupt || inject.lose_cs_control || inject.lose_cs_token || inject.lose_cs_in || inject.silent_nyet || inject.lose_cs_data || inject.late_count || inject.late_control_count || inject.lose_control;
    for (int i = 0; i < dev_count; i++) left |= devs[i].bad_control || devs[i].bad_report;
    const char *missing = running->happened ? running->happened() : 0;
    left |= left_over() != 0;
    bool ok = same && !broken_count && !left && !missing;
    printf("%s %s\n", ok ? "ok   " : "WRONG", running->name);
    if (!same) { show("wanted: ", running->want); show("got:    ", said); }
    if (broken_count) printf("        the host broke a rule: %s\n", broken);
    if (left) printf("        the injected fault did not happen\n");
    if (missing) printf("        %s\n", missing);
#ifdef LAN
    if (getenv("COUNTS")) printf("        said %s: frames whole %d, broken %d, without a link %d; packets of 0 byte %d, sent twice %d; given to the program broken %d, twice %d; longest net_send %u us; ready at %llu ms, end at %llu ms\n",
        said, lan.good, lan.bad, lan.dropped, lan.zero_packets, lan.twice, damaged, ::twice, longest, ready_at / MS, now / MS);
#else
    if (getenv("COUNTS")) printf("        start splits %d, complete splits %d, NYET %d, MDATA %d, ERR %d, dropped by the hub %d, CLEAR_TT_BUFFER %d\n", count.starts, count.completes, count.nyet, count.mdata, count.err, count.aborted, count.cleared);
#endif
    exit(!ok);
}
int main(int argc, char **argv) {
    int n = sizeof cases / sizeof *cases;
    if (argc < 2) { printf("%d\n", n); return 0; }
    running = &cases[atoi(argv[1]) % n];
    running->setup();
    end_of_case = running->ms * MS;
    program();
    finish();                                       // 19 never ends
}
