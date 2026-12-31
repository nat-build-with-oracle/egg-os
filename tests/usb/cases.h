// The cases. Each runs in a process of its own: what is plugged in, what goes wrong, and what the program has to say
struct Case { const char *name; int ms; void (*setup)(); const char *want; const char *(*happened)(); };

#define BEGIN    "USB keyboard\n"
#define HIGH_HUB "port 1 e601:0002 high speed hub\n"
#define FULL_HUB "port 1 e601:0001 full speed hub\n"
static Dev *hub;

static void board_high(Dev *k, int port) { root = hub = high_hub(); kbd = into(k, hub, port); }
static void hub_alone() { root = high_hub(); }
static void high_low() { board_high(low_keys(), 3); typed(kbd, 100, "Hello World 123!\n"); }
static void high_full() { board_high(full_keys(), 2); typed(kbd, 100, "Hello 90\n"); }
static void root_low() { root = kbd = low_keys(); typed(kbd, 100, "low\n"); }
static void root_full() { root = kbd = full_keys(); typed(kbd, 100, "full\n"); }
static void full_full() { root = hub = full_hub(); kbd = into(full_keys(), hub, 2); typed(kbd, 100, "abc\n"); }
static void full_low() { root = hub = full_hub(); kbd = into(low_keys(), hub, 4); typed(kbd, 100, "abc\n"); }
static void high_full_low() { root = high_hub(); hub = into(full_hub(), root, 2); kbd = into(low_keys(), hub, 4); typed(kbd, 100, "deep\n"); }
static void both() { board_high(low_keys(), 1); Dev *f = into(full_keys(), hub, 4); typed(kbd, 100, "low"); typed(f, 1000, "full\n"); }
static void two_interfaces() { board_high(low_keys(), 3); kbd->config = two_config; kbd->config_size = 59; typed(kbd, 100, "ab\n"); }

static void repeat() { board_high(low_keys(), 3); press(kbd, 100, 0, 4); press(kbd, 1100, 0, 0); typed(kbd, 1300, "b"); }
static void again_low() { high_low(); at(3000 * MS, pull_out, hub, 3); Dev *n = low_keys(); n->parent = hub; typed(n, 100, "back\n"); at(3700 * MS, put_in, n, 3); }
static void pull_hub() { board_high(low_keys(), 3); typed(kbd, 100, "x"); at(3000 * MS, pull); }
static void pull_low() { root_low(); at(3000 * MS, pull); Dev *n = full_keys(); typed(n, 100, "new\n"); at(4000 * MS, plug, n); }
static void late_plug() { Dev *k = low_keys(); typed(k, 100, "late\n"); at(2500 * MS, plug, k); }
static void wrap() { high_low(); clock_begin = (0x100000000ull - 2300000) * US; }       // the counter of the timer goes over its end

static void nyet_once() { high_low(); inject.late_count = 20; inject.late = 126 * US; }
static void nyet_twice() { high_low(); inject.late_count = 20; inject.late = 251 * US; }
static void too_late() { high_low(); inject.late_count = 10; inject.late = 376 * US; }
static void nyet_control() { high_low(); inject.late_control_count = 25; inject.late_control = 1700 * US; }
static void nak_control() { high_low(); kbd->nak_for = 7 * MS; }
static void nak_control_full() { root_full(); kbd->nak_for = 7 * MS; }
static void err_report() { high_low(); kbd->bad_report = 3; }
static void err_report_root() { root_low(); kbd->bad_report = 3; }
static void err_control() { high_low(); kbd->bad_control = 2; }
static void err_control_root() { root_low(); kbd->bad_control = 2; }
static void lost_start() { high_low(); inject.lose_ss_interrupt = 5; }
static void lost_start_control() { high_low(); inject.lose_ss_control = 2; }
static void no_idle() { high_low(); kbd->refuse_idle = true; }
static void halted() { board_high(low_keys(), 3); press(kbd, 100, 0, 4); press(kbd, 140, 0, 5); press(kbd, 180, 0, 0); kbd->stall_at = 1; }     // the second report is a new key: it must not get lost

static void lost_answer() { board_high(low_keys(), 3); typed(kbd, 100, "abc\n"); inject.lose_cs_data = 1; }
static void lost_release() { board_high(low_keys(), 3); typed(kbd, 100, "a"); typed(kbd, 1500, "bc\n"); inject.lose_cs_data = 1; inject.lose_from = 2; }
static void lost_control() { high_low(); inject.lose_cs_control = 1; }
static void lost_question() { high_low(); inject.lose_cs_token = 2; }
static void busy_buffer() { high_low(); inject.lose_cs_token = 9999; at(2900 * MS, [](void *, int) { inject.lose_cs_token = 0; }); at(3000 * MS, pull_out, hub, 3); at(3700 * MS, put_in, kbd, 3); }
static void busy_answer() { busy_buffer(); inject.lose_cs_token = 0; inject.lose_cs_in = 9999; at(2900 * MS, [](void *, int) { inject.lose_cs_in = 0; }); }
static void no_reason() { nyet_control(); inject.silent_nyet = 2; }
static const u8 *wide_config() { static u8 c[34]; memcpy(c, keys_config, 34); c[31] = 64; return c; }
static void wide() { board_high(full_keys(), 2); kbd->config = wide_config(); typed(kbd, 100, "Hello 90\n"); }
static void two_parts() { high_low(); inject.late_count = 300; inject.late = 64 * US; }
static void two_parts_hidden() { two_parts(); inject.hide_mdata = 1; }
static void two_parts_broken() { two_parts(); kbd->bad_report = 3; }

static const char *saw_nyet() { return count.nyet < 20 ? "too few NYET" : 0; }
static const char *saw_lost() { return count.nyet < 15 ? "too few NYET" : 0; }
static const char *saw_err() { return count.err != 3 ? "not three ERR" : 0; }
static const char *saw_drop() { return count.aborted < 10 ? "the hub dropped nothing" : 0; }
static const char *saw_splits() { return !count.starts || !count.completes ? "no split transactions" : 0; }
static const char *no_splits() { return count.starts || count.completes ? "split transactions without a high speed hub" : 0; }
static const char *saw_parts_err() { return count.mdata < 4 || count.err != 3 ? "not three reports in two parts that end with ERR" : 0; }
static const char *saw_parts() { return !count.mdata ? "no report came in two parts" : 0; }

#define LOW_3 BEGIN HIGH_HUB "port 1.3 e601:0010 low speed split keyboard\n"
#define HELLO "Hello World 123!\n"
static Case cases[] = {
    { "a high speed hub alone", 3000, hub_alone, BEGIN HIGH_HUB, no_splits },
    { "low speed keyboard behind a high speed hub: found, and it types", 4000, high_low, LOW_3 HELLO, saw_splits },
    { "full speed keyboard behind a high speed hub, packets of 64", 4000, high_full, BEGIN HIGH_HUB "port 1.2 e601:0011 full speed split keyboard\nHello 90\n", saw_splits },
    { "full speed keyboard at the board", 3000, root_full, BEGIN "port 1 e601:0011 full speed keyboard\nfull\n", no_splits },
    { "low speed keyboard at the board", 3000, root_low, BEGIN "port 1 e601:0010 low speed keyboard\nlow\n", no_splits },
    { "full speed keyboard behind a full speed hub", 4000, full_full, BEGIN FULL_HUB "port 1.2 e601:0011 full speed keyboard\nabc\n", no_splits },
    { "low speed keyboard behind a full speed hub", 4000, full_low, BEGIN FULL_HUB "port 1.4 e601:0010 low speed keyboard\nabc\n", no_splits },
    { "low speed keyboard behind a full speed hub behind a high speed hub", 5000, high_full_low,
        BEGIN HIGH_HUB "port 1.2 e601:0001 full speed split hub\nport 1.2.4 e601:0010 low speed split keyboard\ndeep\n", saw_splits },
    { "two keyboards at once, low and full speed", 5000, both,
        BEGIN HIGH_HUB "port 1.1 e601:0010 low speed split keyboard\nport 1.4 e601:0011 full speed split keyboard\nlowfull\n", saw_splits },
    { "a device with two interfaces: the second one is the keyboard", 4000, two_interfaces, LOW_3 "ab\n", saw_splits },
    { "key repeat: after 0.5 s, then 20 in a second", 4000, repeat, LOW_3 "a{10,13}b", saw_splits },
    { "keyboard pulled out of the hub, another one plugged in", 7000, again_low, LOW_3 HELLO "port 1.3 gone\nport 1.3 e601:0010 low speed split keyboard\nback\n", saw_splits },
    { "hub pulled out of the board, with its keyboard", 5000, pull_hub, LOW_3 "xport 1.3 gone\nport 1 gone\n", saw_splits },
    { "keyboard pulled out of the board, another one plugged in", 6500, pull_low, BEGIN "port 1 e601:0010 low speed keyboard\nlow\nport 1 gone\nport 1 e601:0011 full speed keyboard\nnew\n", no_splits },
    { "keyboard plugged in when the program already runs", 5000, late_plug, BEGIN "port 1 e601:0010 low speed keyboard\nlate\n", no_splits },
    { "the microsecond counter goes over its end", 4000, wrap, LOW_3 HELLO, saw_splits },
    { "NYET: a report is ready one microframe later", 4000, nyet_once, LOW_3 HELLO, saw_nyet },
    { "NYET: a report is ready two microframes later", 4000, nyet_twice, LOW_3 HELLO, saw_nyet },
    { "NYET: the hub drops a question that comes too late, the next one gets the report", 4500, too_late, LOW_3 HELLO, saw_drop },
    { "NYET: control transactions take 1.7 ms", 5000, nyet_control, LOW_3 HELLO, saw_nyet },
    { "NAK: the keyboard needs 7 ms for each request, behind the hub", 5000, nak_control, LOW_3 HELLO, saw_splits },
    { "NAK: the keyboard needs 7 ms for each request, at the board", 4000, nak_control_full, BEGIN "port 1 e601:0011 full speed keyboard\nfull\n", no_splits },
    { "ERR: three reports come broken, behind the hub", 4000, err_report, LOW_3 HELLO, saw_err },
    { "ERR: three reports come broken, at the board", 4000, err_report_root, BEGIN "port 1 e601:0010 low speed keyboard\nlow\n", no_splits },
    { "ERR: two broken control answers, behind the hub", 4000, err_control, LOW_3 HELLO, saw_splits },
    { "ERR: two broken control answers, at the board", 4000, err_control_root, BEGIN "port 1 e601:0010 low speed keyboard\nlow\n", no_splits },
    { "ERR: start splits that the hub does not hear, interrupt", 4000, lost_start, LOW_3 HELLO, saw_lost },
    { "ERR: start splits that the hub does not hear, control", 4000, lost_start_control, LOW_3 HELLO, saw_splits },
    { "STALL: the keyboard refuses SET_IDLE", 4000, no_idle, LOW_3 HELLO, saw_splits },
    { "STALL: the interrupt endpoint halts between two keys", 4000, halted, LOW_3 "ab", saw_splits },
    { "ERR: the host does not hear a report that the hub has: it asks again", 4000, lost_answer, LOW_3 "abc\n", saw_splits },
    { "ERR: the host does not hear that a key is up", 4500, lost_release, LOW_3 "abc\n", saw_splits },
    { "ERR: the host does not hear a control answer that the hub has", 4000, lost_control, LOW_3 HELLO, saw_splits },
    { "ERR: two complete splits that the hub does not hear, control", 4000, lost_question, LOW_3 HELLO, saw_splits },
    { "ERR: the hub hears no complete split at all for a while. Then a keyboard is plugged in at the same port", 7000, busy_buffer,
        BEGIN HIGH_HUB "port 1.3 does not answer\n" "port 1.3 e601:0010 low speed split keyboard\n" HELLO, saw_splits },
    { "MDATA: a report over the edge of a microframe comes in two parts", 4000, two_parts, LOW_3 HELLO, saw_parts },
    { "MDATA: the same, and the controller does not show that it was only a part", 4000, two_parts_hidden, LOW_3 HELLO, saw_parts },
    { "MDATA, then ERR: the first part of a broken report does not count", 4000, two_parts_broken, LOW_3 HELLO, saw_parts_err },
    { "ERR: the hub hears no complete split for an answer for a while. Then a keyboard is plugged in at the same port", 7000, busy_answer,
        BEGIN HIGH_HUB "port 1.3 does not answer\n" "port 1.3 e601:0010 low speed split keyboard\n" HELLO, saw_splits },
    { "NYET: the controller halts twice without a reason, control", 5000, no_reason, LOW_3 HELLO, saw_nyet },
    { "full speed keyboard with an endpoint of 64 byte and reports of 8", 4000, wide, BEGIN HIGH_HUB "port 1.2 e601:0011 full speed split keyboard\nHello 90\n", saw_splits },
};
