/* SPDX-License-Identifier: GPL-3.0-only
 * Diatonic regression: actual emulator/audio/MIDI and sequencer resolver. */
#define CF_PLAY_HOLD_FIXTURE
#include "cf_play_hold_test.c"
#undef CF_PLAY_HOLD_FIXTURE

static void quiet(void)
{
    CHECK(!cfc.out.sounding && !cfp.n && !cfp.nb, "roots and bass released");
    CHECK(!cfa_k.n && !cfa_k.cur_on, "live ARP released");
    for (unsigned p = 0; p < 2; ++p)
        for (unsigned i = 0; i < NVOICE; ++i)
            CHECK(!trk[p].v[i].active || !trk[p].v[i].gate, "no gated synth voice after release");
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
/* Exercise the audio recorder's capture and the UI's actual take writer
 * at deterministic tick positions, including replacing a step on overdub. */
static void take_at(unsigned root, unsigned tick)
{
    sqr_ev_t e = {0};
    key(root, 1, 80);
    sqp_rec_chord(&e);
    e.pat = 0; e.bar = 0; e.t = tick;
    sqp_rpush(&e); sq_rec_poll();
    key(root, 0, 100);
    e.kind = 2; e.dur = 48;
    sqp_rpush(&e); sq_rec_poll();
}
static void recording(void)
{
    sq_pat_t *p = &sq_st.pat[0];
    sq_fresh(p, cs.beats);
    squ.rtrk = SQ_CHORDS; squ.rr = sqp_rw; squ.ropen = 0;
    take_at(7, 0); take_at(9, 96);
    CHECK(p->nev == 2, "record C and Dm into separate positions");
    if (p->nev != 2) return;
    CHECK((p->ev[0].algo_oct & SQ_KEY_AUTO) && p->ev[0].mask == 0x91, "capture C as auto chord");
    CHECK((p->ev[1].algo_oct & SQ_KEY_AUTO) && p->ev[1].mask == 0x89, "capture Dm as auto chord");
    sq_ev_t neighbour = p->ev[1];
    take_at(11, 0);
    CHECK(p->nev == 2, "overdub replaces only the targeted step");
    unsigned kept = 0, changed = 0;
    for (unsigned i = 0; i < p->nev; ++i) {
        kept |= !memcmp(&p->ev[i], &neighbour, sizeof neighbour);
        changed |= p->ev[i].pos == 0 && p->ev[i].root == 4 &&
                   p->ev[i].mask == 0x89 && (p->ev[i].algo_oct & SQ_KEY_AUTO);
    }
    CHECK(kept && changed, "overdub keeps neighbour and replaces C with Em");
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
    recording();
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
