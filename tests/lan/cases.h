#include "adapter.h"
// The cases. Each runs in a process of its own. In what the program has to say: > a frame goes out, + it had to go out again, < its answer is
// there and every byte is right. +{0,2} is what we allow after ONE fault: who waits for the answer asks again (net_send says so itself).
// "damaged": what net_receive gave as a frame and was none
struct Case { const char *name; int ms; void (*setup)(); const char *want; const char *(*happened)(); };
#define MAC "02ec00ab1c5d "
#define NO_ECM "no CDC Ethernet (ECM) configuration"
static ns ready_at;

static void three() { talk(60, 60); talk(342, 590); talk(1514, 1514); }
static void sizes() { static const int n[] = { 60, 511, 512, 513, 1023, 1024, 1025, 1513, 1514 }; for (int a : n) talk(a, a); talk(60, 1024); talk(1024, 60); }
static void sizes_64() { static const int n[] = { 60, 63, 64, 65, 128, 192, 1472, 1514 }; for (int a : n) talk(a, a); }
static void many() { for (int i = 0; i < 40; i++) talk(60 + i * 37, 1514 - i * 36); }
static void burst() {                               // eight answers wait in the adapter, one behind the other
    u32 begin = number + 1; int got = 0;
    for (int i = 0; i < 8; i++) { number++; send_frame(100 + i, i & 1 ? 1024 : 700 + i); }
    for (int i = 0; i < 8; i++) got += hear(begin + i, i & 1 ? 1024 : 700 + i, 100);
    put('0' + got);
}
static void ready() { ready_at = now; three(); }
static void long_wait() { talk(60, 1514, 2500); }
static void pulled() {                              // three frames, and then the plug is out. Every call has to come back
    three(); pull(0, 0); longest = 0;
    talk(1514, 60); say(longest < 700000 ? " in time" : " too slow");
}

static void rtl8153() { adapter(); what = three; }
static void rtl8152() { adapter(rtl8152_device); what = three; }
static void ax88179() { adapter(ax88179_device); what = three; }
static void full_speed() { adapter(rtl8153_device, FULL); what = sizes_64; }
static void full_small() { adapter(rtl8153_device, FULL); lan.small = true; what = sizes_64; }
static void lengths() { adapter(); what = sizes; }
static void forty() { adapter(); what = many; }
static void eight() { adapter(); what = burst; }
static void hub_there() { root = high_hub(); }
static void nothing() {}
static void link_late() { adapter(); lan.link_after = 3000 * MS; what = ready; }
static void no_cable() { adapter(); lan.cable = false; what = three; }
static void says_nothing() { adapter(); lan.tells_link = lan.tells_speed = false; what = three; }
static void link_only() { adapter(); lan.tells_speed = false; what = three; }
static void speed_first() { adapter(); lan.speed_first = true; what = three; }
static void speed_only() { adapter(); lan.tells_link = false; what = three; }
static void no_filter() { adapter(); lan.refuse_filter = true; what = three; }
static void slow_answers() { adapter()->nak_for = 400 * MS; what = three; }
static void small() { adapter(); lan.small = true; what = sizes; }
static ns after_ready(int ms) { return now + ms * MS; }
static void busy_out() { three(); lan.out_busy_from = now; lan.out_busy_until = after_ready(300); talk(1514, 60); talk(60, 60); }
static void out_300() { adapter(); what = busy_out; }
static void very_busy_out() { three(); lan.out_busy_from = now; lan.out_busy_until = after_ready(700); talk(1514, 60); talk(60, 60); }
static void out_700() { adapter(); what = very_busy_out; }
static void in_2000() { adapter(); lan.answer_after = 2000 * MS; what = long_wait; }
static void six() { for (int i = 0; i < 6; i++) talk(1514, 1514); }
static void out_lost_first() { adapter(); on_the_way(2, false, 4, LOST); what = six; }      // each frame has 3 packets
static void out_lost_middle() { adapter(); on_the_way(2, false, 5, LOST); what = six; }
static void out_lost_last() { adapter(); on_the_way(2, false, 6, LOST); what = six; }
static void out_unheard() { adapter(); on_the_way(2, false, 5, UNHEARD); what = six; }
static void out_unheard_last() { adapter(); on_the_way(2, false, 6, UNHEARD); what = six; }
static void zero_lost() { adapter(); on_the_way(2, false, 3, LOST); what = [] { talk(1024, 60); talk(1024, 60); talk(60, 60); }; }
static void in_lost_first() { adapter(); on_the_way(1, true, 4, LOST); what = six; }
static void in_lost_middle() { adapter(); on_the_way(1, true, 5, LOST); what = six; }
static void in_unheard() { adapter(); on_the_way(1, true, 5, UNHEARD); what = six; }
static void in_unheard_last() { adapter(); on_the_way(1, true, 6, UNHEARD); what = six; }
static void toggle_in() { adapter(); lan.flip_in = 3; what = six; }
static void toggle_out() { adapter(); lan.flip_out = 3; what = six; }
static void setup_lost() { adapter(); on_the_way(0, false, 1, LOST); on_the_way(0, false, 7, LOST); what = three; }
static void data_lost() { adapter(); on_the_way(0, true, 1, LOST); on_the_way(0, true, 6, LOST); on_the_way(0, true, 11, LOST); what = three; }
static void data_unheard() { adapter(); on_the_way(0, true, 3, UNHEARD); on_the_way(0, true, 8, UNHEARD); what = three; }
static void notice_lost() { adapter(); lan.link_after = 500 * MS; on_the_way(3, true, 3, LOST); what = three; }
static void notice_unheard() { adapter(); lan.link_after = 500 * MS; on_the_way(3, true, 1, UNHEARD); what = three; }
static void halted_in() { adapter(); lan.halt_at = 4; what = [] { talk(60, 60); talk(60, 60); talk(60, 60); talk(60, 60); talk(60, 60); }; }
static void halted_out() { halted_in(); lan.halt_at = 0; lan.halt_out_at = 3; }
static void unplugged() { adapter(); what = pulled; }
static void unplugged_early() { adapter(); lan.link_after = 5000 * MS; at(3000 * MS, pull); what = three; }

static const char *clean() { return damaged ? "net_receive gave a broken frame as a whole one" : lan.bad ? "the adapter got a broken frame" : twice ? "an answer came twice" : 0; }
static const char *ecm() {                          // what a host has to have done
    if (root->configured != 2 || lan.setting != 1) return "not configuration 2 with setting 1";
    return lan.filter != 0x0C && !lan.refuse_filter ? "the packet filter is not \"to us, and to all\"" : clean();
}
static const char *untouched() { return root->configured ? "it was configured although nobody here can use it" : 0; }
static const char *zero() { return lan.zero_packets < 3 ? "no packet of 0 byte after a frame that is a multiple of 512" : ecm(); }
static const char *in_time() { return ready_at < 3100 * MS || ready_at > 3500 * MS ? "it was not ready within 0.1 s after the link" : ecm(); }
static const char *recovered() { return root && root->configured != 2 ? "not configuration 2" : 0; }
static const char *nothing_torn() { return damaged ? "net_receive gave the rest of a broken frame as if it were a frame" : 0; }
static const char *no_frame_lost() { return lan.dropped ? "a frame went out before there was a link" : ecm(); }

#define THREE MAC "><><><"
#define SIX   MAC "><><><><><><"
static Case cases[] = {
    { "RTL8153, high speed: found at its second configuration, MAC read, frames go and come", 20000, rtl8153, THREE, ecm },
    { "RTL8152, high speed", 20000, rtl8152, THREE, ecm },
    { "AX88179: it has no ECM, and the program says so", 20000, ax88179, NO_ECM, untouched },
    { "the same RTL8153 at a full speed port: packets of 64", 20000, full_speed, MAC "><><><><><><><><", ecm },
    { "a hub at the port instead of an adapter", 20000, hub_there, "this is a hub, the adapter has to be at the port of the board itself", 0 },
    { "nothing at the port", 20000, nothing, "nothing at the USB port", 0 },
    { "frames of 511, 512, 513, 1024 ... byte: after a multiple of 512 a packet of 0 byte, both ways", 20000, lengths, MAC "><><><><><><><><><><><", zero },
    { "40 frames of all lengths", 20000, forty, MAC "><><><><><><><><><><><><><><><><><><><><><><><><><><><><><><><><><><><><><><><><", ecm },
    { "eight answers wait in the adapter, one behind the other", 20000, eight, MAC "8", ecm },
    { "the link comes up after 3 s", 20000, link_late, THREE, in_time },
    { "no LAN cable", 20000, no_cable, "no link: is the LAN cable in at both ends?", 0 },
    { "an adapter that never says anything about the link", 30000, says_nothing, THREE, no_frame_lost },
    { "an adapter that tells the link, but not the speed", 5000, link_only, THREE, ecm },
    { "an adapter that tells first the speed, then the link", 5000, speed_first, THREE, ecm },
    { "an adapter that tells the speed, but not the link", 30000, speed_only, THREE, no_frame_lost },
    { "STALL: it refuses the packet filter", 20000, no_filter, THREE, ecm },
    { "NAK: 400 ms before each control answer", 60000, slow_answers, THREE, ecm },
    { "NAK: 300 ms no room for a frame", 20000, out_300, THREE "><><", ecm },
    { "NAK: 700 ms no room. A frame may get lost, the next ones may not", 20000, out_700, THREE ">+{0,2}<><", recovered },
    { "NAK: the answer comes after 2 s", 20000, in_2000, MAC "><", ecm },
    { "NYET: after each packet no room for 0.1 ms", 20000, small, MAC "><><><><><><><><><><><", ecm },
    { "full speed: after each packet no room for 0.1 ms", 20000, full_small, MAC "><><><><><><><><", ecm },
    { "ERR: a SETUP packet gets lost, twice", 20000, setup_lost, THREE, ecm },
    { "ERR: three control answers come broken", 20000, data_lost, THREE, ecm },
    { "ERR: the ACK for a control answer gets lost, twice", 20000, data_unheard, THREE, ecm },
    { "ERR: the notice about the link comes broken", 20000, notice_lost, THREE, ecm },
    { "ERR: the ACK for a notice gets lost, the notice comes again", 20000, notice_unheard, THREE, ecm },
    { "ERR: out, the first packet of a frame gets lost", 20000, out_lost_first, MAC "><>+{0,2}<><><><><", recovered },
    { "ERR: out, the second packet of a frame gets lost", 20000, out_lost_middle, MAC "><>+{0,2}<><><><><", recovered },
    { "ERR: out, the last packet of a frame gets lost", 20000, out_lost_last, MAC "><>+{0,2}<><><><><", recovered },
    { "ERR: out, the packet of 0 byte gets lost", 20000, zero_lost, MAC ">+{0,2}<><><", recovered },
    { "ERR: out, the ACK for the second packet gets lost", 20000, out_unheard, MAC "><>+{0,2}<><><><><", recovered },
    { "ERR: out, the ACK for the last packet gets lost", 20000, out_unheard_last, MAC "><>+{0,1}<>+{0,1}<><><><", recovered },
    { "ERR: in, the first packet of an answer comes broken", 20000, in_lost_first, MAC "><>+{0,2}<><><><><", recovered },
    { "ERR: in, the second packet of an answer comes broken", 20000, in_lost_middle, MAC "><>+{0,2}<><><><><", recovered },
    { "ERR: in, the same: the rest of that answer is not given to the program as a frame", 20000, in_lost_middle, MAC "><>+{0,2}<><><><><", nothing_torn },
    { "ERR: in, the ACK for the second packet gets lost: it comes twice, and counts once", 20000, in_unheard, SIX, ecm },
    { "ERR: in, the ACK for the last packet gets lost", 20000, in_unheard_last, SIX, ecm },
    { "toggle: the adapter goes on with the wrong one, in", 20000, toggle_in, MAC "><><>+{0,2}<><><><", recovered },
    { "toggle: the adapter goes on with the wrong one, out", 20000, toggle_out, MAC "><><><>+{0,2}<><><", recovered },
    { "STALL: the bulk IN endpoint halts once", 20000, halted_in, MAC "><><><>+{0,3}<><", recovered },
    { "STALL: the bulk OUT endpoint halts once", 20000, halted_out, MAC "><><><>+{0,3}<><", recovered },
    { "unplugged while it runs: every call comes back", 20000, unplugged, THREE ">+++++? in time", 0 },
    { "unplugged while it waits for the link", 60000, unplugged_early, "no link: is the LAN cable in at both ends?", 0 },
};
