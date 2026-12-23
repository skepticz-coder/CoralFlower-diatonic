/* SPDX-License-Identifier: GPL-3.0-only
 * Diatonic regression: actual emulator/audio/MIDI and sequencer resolver. */
#define main cf_play_hold_fixture_main
#include "cf_play_hold_test.c"
#undef main

static void quiet(void)
{
    CHECK(!cfc.out.sounding && !cfp.n && !cfp.nb, "roots and bass released");
    CHECK(!cfa_k.n && !cfa_k.cur_on, "live ARP released");
    for (unsigned ch = 0; ch < 16; ++ch)
        for (unsigned n = 0; n < 128; ++n)
            CHECK(!midi_held[ch][n], "no hanging MIDI note");
}
static void sequence(void)
{
    cf_chord_cfg_t cfg = cs.chord;
    cf_chord_t c;
    sq_ev_t e = {0}, out;
    e.trk = SQ_CHORDS; e.rootkey = 9; e.algo_oct = CF_ALG_TOP | (3u << 2);
    e.n = 1; e.mask = 1;
    cfg.quantize = CF_Q_KEY;
    CHECK(sq_resolve_now(&c, &e, &cfg, &out) && out.n == 1, "legacy bare step stays single");
    e.algo_oct |= SQ_KEY_AUTO; e.n = 3; e.mask = 0x89;
    CHECK(sq_resolve_now(&c, &e, &cfg, &out) && out.mask == 0x89, "automatic Dm step");
    cfg.quantize = CF_Q_BASIC;
    CHECK(sq_resolve_now(&c, &e, &cfg, &out) && out.mask == 0x89, "automatic step retained after mode exit");
    cfg.tonic = 7;
    CHECK(sq_resolve_now(&c, &e, &cfg, &out) && out.root == 9 && out.mask == 0x89, "Follow transposes auto step");
}
int main(void)
{
    web_boot(); pump(2100);
    cs.chord.algo = CF_ALG_TOP;
    cs.chord.quantize = CF_Q_BASIC; cs.chord.tonic = 0; cs.chord.scale = CF_SC_MAJOR;
    cs.retrig = CF_RT_WAIT; cs.midi_out = 1; cs.bass_on = 1;
    cs.ch_chord = 0; cs.ch_bass = 1;
    cf_send_config(); pump(50);
    web_enc(EMU_E_K1, 2); pump(80);
    CHECK(cs.chord.quantize == CF_Q_KEY && cfc.cfg.quantize == CF_Q_KEY, "HOME K1 reaches Diatonic");
    sequence();
    for (int arp = 0; arp < 4; ++arp) {
        cu.arp_on = arp != 0;
        cs.arp.mode = arp == 2 ? CF_ARP_DOWN : arp == 3 ? CF_ARP_STRUM_UP : CF_ARP_UP;
        cs.arp.latch = 0;
        cf_send_config(); pump(100);
        key(9,1,600); CHECK(cfc.out.mask == 0x89 && cfc.out.n == 3, "Dm automatically");
        if (arp) CHECK(cfa_k.n == 3, "ARP sees all three tones");
        key(20,1,350); CHECK(cfc.out.mask == 0x91, "major override under held D");
        key(20,0,350); CHECK(cfc.out.mask == 0x89, "release restores Dm");
        key(9,0,1200); quiet();
        for (int i = 0; i < 60; ++i) {
            key(7,1,5); key(22,1,5); key(9,1,5);
            key(7,0,5); key(22,0,5); key(9,0,5);
        }
        pump(1500); quiet();
    }
    printf("cf_diatonic_integration: %u checks, %u failures\n", checks, failed);
    return failed != 0;
}
