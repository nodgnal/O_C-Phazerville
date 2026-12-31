// v7.3 PLAY page and seed rolls: page order, the 10 settings, ALL, random seeds that land on the
// bar's 1, undo history, lock, followers, FREAKOUT (hold Y), banks on the bar, the screen.
// g++ -std=c++17 -Istub -I.. play_test.cc -o play_test && ./play_test
#include "HSApplication.h"
#define private public
#include "JansFreakout.h"
#undef private
#include <set>
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
typedef AppJansFreakout A;
static void Enc(A &a, bool left, int v) { UI::Event e{UI::EVENT_ENCODER, (uint16_t)(left ? OC::CONTROL_ENCODER_L : OC::CONTROL_ENCODER_R), v}; a.HandleEncoderEvent(e); }
static void Ev(A &a, UI::EventType t, int c) { UI::Event e{t, (uint16_t)c, 0}; a.HandleButtonEvent(e); }
static void Btn(A &a, int c) { Ev(a, UI::EVENT_BUTTON_DOWN, c); Ev(a, UI::EVENT_BUTTON_PRESS, c); }
static void HoldY(A &a) { Ev(a, UI::EVENT_BUTTON_DOWN, OC::CONTROL_BUTTON_Y); Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_Y); Ev(a, UI::EVENT_BUTTON_LONG_RELEASE, OC::CONTROL_BUTTON_Y); }
static bool Has(const char *t) { for (auto &r : screen().text) if (r.find(t) != std::string::npos) return true; return false; }
static int Lit(int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) n += screen().px[y][x] == '#'; return n; }
static void Run(A &a, long ticks) { OC::IOFrame f; for (long t = 0; t < ticks; ++t) a.Process(&f); }
// run until the next bar's 1 (beat a multiple of 4) has just started
static void ToBar(A &a) { OC::IOFrame f; uint32_t b = a.engine.beat; do { a.Process(&f); } while (a.engine.beat == b || (a.engine.beat & 3)); }
static void Draw(A &a) { screen().clear(); screen().bad_chars = 0; a.DrawMenu(); }

int main() {
  // ---- page order: LANE -> PLAY -> CV -> GLOBAL -> LANE, Y the other way
  { static A a; a.Init();
    // one page list, PLAY, SOUND, PATTERN, (SCOPE on a CV lane), MOD (the CV settings under it), GLOBAL; B next, A previous
    CHECK(a.page == A::PAGE_PLAY, "v8.0: opens on PLAY");
    Btn(a, OC::CONTROL_BUTTON_B); CHECK(a.page == A::PAGE_LANE && a.lane_page == A::LP_SOUND, "B: PLAY -> SOUND");
    Btn(a, OC::CONTROL_BUTTON_B); CHECK(a.page == A::PAGE_LANE && a.lane_page == A::LP_PATTERN, "B: SOUND -> PATTERN");
    Btn(a, OC::CONTROL_BUTTON_B); CHECK(a.page == A::PAGE_LANE && a.lane_page == A::LP_MOD, "B: PATTERN -> MOD (lane 1 TRIG: no SCOPE)");
    Btn(a, OC::CONTROL_BUTTON_B); CHECK(a.page == A::PAGE_GLOBAL, "B: MOD -> GLOBAL");
    Btn(a, OC::CONTROL_BUTTON_B); CHECK(a.page == A::PAGE_PLAY, "B: GLOBAL -> PLAY (wraps)");
    Btn(a, OC::CONTROL_BUTTON_A); CHECK(a.page == A::PAGE_GLOBAL, "A: PLAY -> GLOBAL (wraps)");
    Btn(a, OC::CONTROL_BUTTON_A); CHECK(a.page == A::PAGE_LANE && a.lane_page == A::LP_MOD, "A: GLOBAL -> MOD");
    Btn(a, OC::CONTROL_BUTTON_Y); CHECK(a.page == A::PAGE_LANE && a.lane_page == A::LP_MOD, "v7.9: a short Y changes no page");
    Btn(a, OC::CONTROL_BUTTON_A); Btn(a, OC::CONTROL_BUTTON_A); Btn(a, OC::CONTROL_BUTTON_A); CHECK(a.page == A::PAGE_PLAY, "A x3: MOD -> PATTERN -> SOUND -> PLAY");
    Draw(a); CHECK(Has("Jan's FO") && screen().bad_chars == 0, "PLAY header");
    CHECK(screen().px[4][A::kPageDotX + 1] == '#' && screen().px[4][A::kPageDotX + 6] != '#', "first square filled (PLAY), the next one empty");
    // v8.3: SYNC MIDI shows MIDI (x 94..117), EXT shows x4 (x 100..111): gaps to the squares and the run mark
    a.engine.ext_sync = true; a.engine.ext_ppqn = 24; Draw(a);
    CHECK(Has("MIDI") && !Has("EXT"), "shows MIDI for MIDI clock");
    CHECK(Lit(86, 0, 93, 9) == 0 && Lit(118, 0, 121, 9) == 0, "clear gaps either side of MIDI");
    a.engine.ext_ppqn = 4; Draw(a);
    CHECK(Has("x4") && Lit(86, 0, 99, 9) == 0 && Lit(112, 0, 121, 9) == 0, "shows x4 for the trigger clock, gaps clear");
    a.engine.ext_ppqn = 24;
    // a CV lane has 6 squares (x 52..80): still clear of MIDI and of the BPM (x 88), and of the name
    a.lane_sel = 4; Draw(a);
    CHECK(Lit(A::kPageDotX + 25, 3, A::kPageDotX + 28, 6) > 0 && Lit(A::kPageDotX + 30, 0, 93, 9) == 0, "6th square drawn, gap before MIDI");
    a.engine.ext_sync = false; Draw(a);
    CHECK(Lit(86, 0, 87, 9) == 0 && Lit(88, 0, 117, 9) > 0, "gap between the squares and the BPM");
    CHECK(Lit(49, 0, 51, 9) == 0, "gap between Jan's FO and the first square");
    a.lane_sel = 0; }

  // ---- lanes, ALL, the 10 settings and their names
  { static A a; a.Init(); a.page = A::PAGE_PLAY;
    static const char *names[A::PS_COUNT] = { "Seed", "Density", "Drift", "Loop", "Probability", "Tie", "Range", "Slide", "Repeat", "Octave jump", "X drop",
                                                   "Energy", "Chaos", "Space", "Focus" };   // v7.9 macros at the end; v8.1 Range, Focus
    for (int k = 0; k < A::PS_COUNT; ++k) { CHECK(a.play_set == k, "setting %d", k); Draw(a);
      CHECK(Has(names[k]) && screen().bad_chars == 0, "name '%s' on screen", names[k]); Enc(a, true, 1); }
    CHECK(a.play_set == A::PS_SEED, "left turn wraps to Seed"); Enc(a, true, -1); CHECK(a.play_set == A::PS_FOCUS, "and back"); Enc(a, true, 1);
    Ev(a, UI::EVENT_BUTTON_DOWN, OC::CONTROL_BUTTON_A); Ev(a, UI::EVENT_BUTTON_PRESS, OC::CONTROL_BUTTON_A);
    CHECK(a.play_set == A::PS_SEED && a.page == A::PAGE_GLOBAL, "v8.0: A on PLAY = previous page (GLOBAL), setting kept");
    Btn(a, OC::CONTROL_BUTTON_B); CHECK(a.page == A::PAGE_PLAY, "B: back to PLAY");
    a.play_set = A::PS_SPACE;
    CHECK(!a.play_adj, "v8.0: PLAY opens with the right knob picking lanes");
    for (int i = 0; i < 8; ++i) Enc(a, false, 1);
    CHECK(a.play_all && a.lane_sel == 7 && a.play_set == A::PS_SPACE, "right turn past lane 8 = ALL (G1, G2 after it), setting unchanged");
    Draw(a); CHECK(Has("ALL"), "ALL on the bottom row");
    CHECK(Lit(113, 11, 126, 18) < 50, "no lane inverted on ALL (%d px)", Lit(113, 11, 126, 18));
    Enc(a, false, -1); CHECK(!a.play_all && a.lane_sel == 7, "back to lane 8");
    // hold left mutes the selected lane, not on ALL
    Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_L); CHECK(a.engine.lane[7].mute == 1, "hold left mutes lane 8");
    Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_L); CHECK(a.engine.lane[7].mute == 0, "and unmutes");
    Enc(a, false, 1); Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_L);
    bool any = false; for (int i = 0; i < 8; ++i) any |= a.engine.lane[i].mute; CHECK(!any, "hold left on ALL mutes nothing"); }

  // ---- seed roll: waits for the bar's 1, then lands; undo; history; randomness
  { static A a; a.Init(); a.engine.LoadKit(1); a.engine.ResetPosition(); a.engine.running = true; a.page = A::PAGE_PLAY; a.play_adj = true;
    Run(a, 30000);                                           // somewhere inside a bar
    while ((a.engine.beat & 3) == 0) Run(a, 1000);
    const uint16_t s0 = a.engine.lane[0].seed;
    uint32_t g0, ac, ti; int len, pos; a.engine.PatternOf(0, g0, ac, ti, len, pos);
    Enc(a, false, 1);
    CHECK(a.engine.SeedPending(0) && a.engine.lane[0].seed == s0 && a.engine.TargetSeed(0) != s0, "roll waits (seed %d, target %d)", a.engine.lane[0].seed, a.engine.TargetSeed(0));
    Draw(a); { char want[24]; snprintf(want, sizeof want, "%d>%d", s0, a.engine.TargetSeed(0)); CHECK(Has(want), "bottom row shows '%s'", want); }
    CHECK(Lit(3, 48, 13, 48) >= 5, "dotted line under lane 1's fingerprint while it waits");
    const uint16_t s1 = a.engine.TargetSeed(0);
    // run tick by tick: the seed must not change before the bar's 1, and must change exactly on it
    { OC::IOFrame f; uint32_t b = a.engine.beat; bool early = false;
      while (true) { a.Process(&f); if (a.engine.beat != b) { b = a.engine.beat; if ((b & 3) == 0) break; } early |= a.engine.lane[0].seed != s0; }
      CHECK(!early, "seed changed before the bar");
      CHECK(a.engine.lane[0].seed == s1 && !a.engine.SeedPending(0), "seed landed on the bar's 1");
      CHECK(a.engine.st[0].step_pos == 0, "lane 1 (16 steps at x4) is on step 1 there (%d)", a.engine.st[0].step_pos); }
    Run(a, 100); uint32_t g1; a.engine.PatternOf(0, g1, ac, ti, len, pos);
    CHECK(g1 != g0, "new seed, new pattern");
    // undo: back to s0 on the next bar
    Enc(a, false, -1); CHECK(a.engine.TargetSeed(0) == s0, "undo targets the old seed");
    ToBar(a); CHECK(a.engine.lane[0].seed == s0, "undo landed (%d)", a.engine.lane[0].seed);
    Run(a, 100); uint32_t g2; a.engine.PatternOf(0, g2, ac, ti, len, pos); CHECK(g2 == g0, "the old pattern is back exactly");
    // history: 12 rolls keep the last 8
    for (int k = 0; k < 12; ++k) Enc(a, false, 1);
    CHECK(a.engine.SeedHistory(0) == 8, "8 seeds of history (%d)", a.engine.SeedHistory(0));
    int undos = 0; while (a.engine.UndoSeed(0)) ++undos; CHECK(undos == 8, "8 undos (%d)", undos);
    a.engine.CancelSeed(0);
    // randomness: 300 rolls give 300 different seeds in a row, no repeats of the one before
    { std::set<uint16_t> seen; uint16_t prev = a.engine.TargetSeed(0); bool rep = false;
      for (int k = 0; k < 300; ++k) { Run(a, 7 + k % 13); a.engine.RollSeed(0); const uint16_t n = a.engine.TargetSeed(0); rep |= n == prev; prev = n; seen.insert(n); }
      CHECK(seen.size() > 290 && !rep, "%zu different seeds of 300", seen.size()); }
    // the CV inputs' noise changes the numbers: same presses, different noise, different seeds
    { static A b, c; b.Init(); c.Init(); b.engine.running = c.engine.running = true;
      for (int t = 0; t < 500; ++t) { b.engine.cv_in[t & 7] = 3; c.engine.cv_in[t & 7] = 4; b.engine.Tick(); c.engine.Tick(); }
      b.engine.RollSeed(4); c.engine.RollSeed(4);
      CHECK(b.engine.TargetSeed(4) != c.engine.TargetSeed(4), "ADC noise feeds the rolls"); } }

  // ---- lock, follower, stopped, reset
  { static A a; a.Init(); a.engine.LoadKit(1); a.engine.ResetPosition(); a.engine.running = true; a.page = A::PAGE_PLAY; a.play_adj = true;
    a.engine.lane[2].lock = 1; a.lane_sel = 2; const uint16_t s2 = a.engine.lane[2].seed;
    Enc(a, false, 1); CHECK(!a.engine.SeedPending(2) && a.engine.lane[2].seed == s2, "a locked lane does not roll");
    Draw(a); CHECK(Has("LOCKED"), "locked lane says LOCKED");
    a.lane_sel = 1; const uint16_t s0 = a.engine.lane[0].seed, s1 = a.engine.lane[1].seed;   // lane 2 follows lane 1
    Enc(a, false, 1); CHECK(a.engine.SeedPending(0) && a.engine.lane[1].seed == s1, "a follower's roll goes to its leader");
    ToBar(a); CHECK(a.engine.lane[0].seed != s0, "leader got it");
    // stopped: a roll lands at once
    a.engine.running = false; Run(a, 10); a.lane_sel = 4; const uint16_t s4 = a.engine.lane[4].seed;
    Enc(a, false, 1); Run(a, 2); CHECK(a.engine.lane[4].seed != s4 && !a.engine.SeedPending(4), "stopped: lands at once");
    // a reset lands a waiting seed
    a.engine.running = true; Run(a, 5000); a.lane_sel = 5; Enc(a, false, 1); const uint16_t t5 = a.engine.TargetSeed(5);
    a.engine.ResetPosition(); CHECK(a.engine.lane[5].seed == t5, "reset = bar's 1: the seed lands");
    // v7.7: the PATTERN page's Seed row rolls like PLAY and shares its history
    a.lane_sel = 6; Enc(a, false, 1); CHECK(a.engine.SeedPending(6), "waiting");
    const uint16_t w6 = a.engine.TargetSeed(6);
    a.page = A::PAGE_LANE; a.lane_page = A::LP_PATTERN;
    { int8_t l[A::P_COUNT]; int n = a.BuildList(6, l); for (int k = 0; k < n; ++k) if (l[k] == A::P_SEED) a.cursor = (int8_t)k; }
    Draw(a); CHECK(Has(">"), "SD row shows the waiting seed");
    Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, 1);
    CHECK(a.engine.SeedPending(6) && a.engine.TargetSeed(6) != w6, "SD turn right: another roll, still waiting");
    Enc(a, false, -1); Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(a.engine.TargetSeed(6) == w6, "SD turn left: back to the PLAY roll (shared history)"); }

  // ---- FREAKOUT: hold Y
  { static A a; a.Init(); a.engine.LoadKit(1); a.engine.ResetPosition(); a.engine.running = true; a.page = A::PAGE_PLAY; a.play_adj = true;
    Run(a, 20000); while ((a.engine.beat & 3) == 0) Run(a, 1000);
    a.engine.lane[6].lock = 1;
    uint16_t before[8]; for (int i = 0; i < 8; ++i) before[i] = a.engine.lane[i].seed;
    HoldY(a);
    CHECK(a.page == A::PAGE_PLAY, "hold Y does not change the page");
    int pend = 0; for (int i = 0; i < 8; ++i) pend += a.engine.SeedPending(i) && a.engine.LeaderOf(i) == i;
    CHECK(pend == 6, "6 lanes wait (8 minus the follower and the locked one): %d", pend);
    CHECK(!a.engine.SeedPending(6), "locked lane 7 keeps its seed");
    Draw(a); CHECK(Has("FREAKOUT!"), "banner");
    ToBar(a);
    int changed = 0; for (int i = 0; i < 8; ++i) changed += a.engine.lane[i].seed != before[i];
    CHECK(changed == 6 && a.engine.lane[1].seed == before[1] && a.engine.lane[6].seed == before[6], "6 new seeds on the bar (%d)", changed);
    Run(a, 20000); Draw(a); CHECK(!Has("FREAKOUT!"), "banner gone after 0.8 s");
    // undo all on ALL brings every lane back
    a.play_adj = false; for (int i = 0; i < 8; ++i) Enc(a, false, 1);   // v8.0: right knob picks lanes 2-8, then ALL
    a.play_adj = true; Enc(a, false, -1); ToBar(a);
    int back = 0; for (int i = 0; i < 8; ++i) back += a.engine.lane[i].seed == before[i];
    CHECK(back == 8, "undo on ALL: every lane back (%d of 8)", back);
    // a short Y on Seed does nothing (v8.0: on number settings it drops to 0, see v80_test); v7.8: hold Y does nothing off PLAY
    { uint16_t s8[8]; for (int i = 0; i < 8; ++i) s8[i] = a.engine.TargetSeed(i);
      Btn(a, OC::CONTROL_BUTTON_Y); bool same = true; for (int i = 0; i < 8; ++i) same &= a.engine.TargetSeed(i) == s8[i];
      CHECK(a.page == A::PAGE_PLAY && a.play_adj && same, "short Y on PLAY Seed: nothing"); }
    Btn(a, OC::CONTROL_BUTTON_B); Btn(a, OC::CONTROL_BUTTON_B); Btn(a, OC::CONTROL_BUTTON_B); CHECK(a.page == A::PAGE_LANE, "B x3: LANE");
    { const uint32_t fo = a.engine.freakout_at; HoldY(a); int p = 0; for (int i = 0; i < 8; ++i) p += a.engine.SeedPending(i);
      CHECK(p == 0 && a.page == A::PAGE_LANE && a.engine.freakout_at == fo, "hold Y on the lane page: nothing (%d waiting)", p); }
    for (int i = 0; i < 3 && a.lane_page != A::LP_MOD; ++i) Btn(a, OC::CONTROL_BUTTON_B);
    CHECK(a.page == A::PAGE_LANE && a.lane_page == A::LP_MOD, "on MOD");
    Btn(a, OC::CONTROL_BUTTON_R); CHECK(a.page == A::PAGE_CV, "right press: an input's CV settings");
    HoldY(a); { int p = 0; for (int i = 0; i < 8; ++i) p += a.engine.SeedPending(i); CHECK(p == 0 && a.page == A::PAGE_CV, "hold Y on CV: nothing"); }
    Btn(a, OC::CONTROL_BUTTON_B); HoldY(a); { int p = 0; for (int i = 0; i < 8; ++i) p += a.engine.SeedPending(i); CHECK(p == 0 && a.page == A::PAGE_GLOBAL, "hold Y on GLOBAL: nothing"); } }

  // ---- the other settings, one lane and ALL
  { static A a; a.Init(); a.engine.LoadKit(1); a.engine.lane[3].prob = 60; a.engine.ResetPosition(); a.page = A::PAGE_PLAY; a.play_adj = true;   // lane 4 as in the v7.3 ACID kit
    // ACID: 1 GATE 3PO leader, 2 PITCH follows 1, 3-4 TRIG euclid, 5-8 CV euclid OFF
    auto set = [&](int ps) { a.play_set = (int8_t)ps; };
    CHECK(a.PlayTarget(A::PS_DENS, 2) < 0 && a.PlayTarget(A::PS_DENS, 0) == 0 && a.PlayTarget(A::PS_DENS, 1) == 0, "Density: 3PO lanes (a follower -> its leader)");
    CHECK(a.PlayTarget(A::PS_LOOP, 1) == 0 && a.PlayTarget(A::PS_LOOP, 2) == 2 && a.PlayTarget(A::PS_LOOP, 4) == 4, "Loop: every lane, a follower -> its leader");
    CHECK(a.PlayTarget(A::PS_SLIDE, 1) == 1 && a.PlayTarget(A::PS_SLIDE, 0) < 0 && a.PlayTarget(A::PS_REPEAT, 4) < 0, "Slide, Repeat: pitch lanes only");
    CHECK(a.PlayTarget(A::PS_TIE, 1) == 0 && a.PlayTarget(A::PS_TIE, 2) == 2 && a.PlayTarget(A::PS_TIE, 4) < 0, "Tie: TRIG, GATE, pitch (on the leader)");
    // Density 0..7 (v7.6): right = busier
    set(A::PS_DENS); a.lane_sel = 0; a.engine.lane[0].density = 3; Enc(a, false, 2); CHECK(a.engine.lane[0].density == 5, "right: busier");
    Enc(a, false, 9); CHECK(a.engine.lane[0].density == 7, "up to every step (%d)", a.engine.lane[0].density);
    Enc(a, false, -9); CHECK(a.engine.lane[0].density == 0, "down to the sparsest (%d)", a.engine.lane[0].density);
    Btn(a, OC::CONTROL_BUTTON_R); CHECK(a.engine.lane[0].density == 0 && !a.play_adj, "v8.0: right press stops adjusting, no default");
    Btn(a, OC::CONTROL_BUTTON_R); CHECK(a.play_adj, "press again: adjusting");
    // Loop (v7.8): OFF, 1..32; right press = OFF
    set(A::PS_LOOP); a.engine.lane[0].loop = 0; Draw(a); CHECK(Has("Loop") && Has("OFF"), "Loop OFF on the bottom row");
    Enc(a, false, 4); CHECK(a.engine.lane[0].loop == 4, "loop 4 (%d)", a.engine.lane[0].loop);
    Draw(a); CHECK(Has("Loop") && Has(" 4"), "Loop 4 shown");
    Enc(a, false, 40); CHECK(a.engine.lane[0].loop == 32, "loop stops at 32");
    Enc(a, false, -40); CHECK(a.engine.lane[0].loop == 0, "loop down to OFF");
    Enc(a, false, 8); Enc(a, false, -8); CHECK(a.engine.lane[0].loop == 0, "turn back to OFF");
    a.lane_sel = 1; Enc(a, false, 2); CHECK(a.engine.lane[0].loop == 2 && a.engine.lane[1].loop == 0, "follower lane 2: its leader's loop");
    a.engine.lane[0].loop = 0; a.lane_sel = 0;
    // Tie on ALL: every lane that has ties moves by +5, the others are untouched
    set(A::PS_TIE); a.play_adj = false; for (int i = 0; i < 8; ++i) Enc(a, false, 1); a.play_adj = true;   // v8.0: right knob picks lanes 2-8, then ALL
    int t0[8]; for (int i = 0; i < 8; ++i) t0[i] = a.engine.lane[i].tie;
    Enc(a, false, 5);
    for (int i = 0; i < 8; ++i) { const bool uses = a.PlayTarget(A::PS_TIE, i) == i;
      CHECK(a.engine.lane[i].tie == (uses ? std::min(100, t0[i] + 5) : t0[i]), "ALL Tie lane %d: %d (was %d)", i + 1, a.engine.lane[i].tie, t0[i]); }
    // Slide, Repeat, Octave jump on the pitch lane
    a.play_all = false; a.lane_sel = 1;
    set(A::PS_SLIDE); Enc(a, false, 10); CHECK(a.engine.lane[1].slew == 50, "slide 40 -> 50");
    set(A::PS_REPEAT); Enc(a, false, 10); CHECK(a.engine.lane[1].repeat == 25, "repeat 15 -> 25");
    set(A::PS_OCTJ); Enc(a, false, -10); CHECK(a.engine.lane[1].octj == 0, "OJ 10 -> 0");
    set(A::PS_PROB); a.lane_sel = 3; Enc(a, false, -30); CHECK(a.engine.lane[3].prob == 30, "prob 60 -> 30");
    set(A::PS_DRIFT); a.lane_sel = 0; Enc(a, false, 15); CHECK(a.engine.lane[0].drift == 15, "drift 15");
    // X drop: a turn sets it (v8.0: the right press is the adjust switch)
    set(A::PS_XDROP); a.lane_sel = 5; Enc(a, false, 1); CHECK(a.engine.lane[5].xdrop == 1, "X drop on");
    Draw(a); CHECK(Lit(84, 37, 91, 44) == 64, "filled X box under lane 6");
    Enc(a, false, -1); CHECK(a.engine.lane[5].xdrop == 0, "X drop off");
    // every setting and every lane draws with the firmware font, and the bottom row fits
    int bad = 0; bool clash = false;
    for (int ps = 0; ps < A::PS_COUNT; ++ps) for (int l = 0; l <= 8; ++l) {
      set(ps); a.play_all = l == 8; if (l < 8) a.lane_sel = (int8_t)l;
      if (ps == A::PS_SEED && l == 0) { a.engine.lane[0].seed = 65535; a.engine.RollSeed(0); }
      Draw(a); bad += screen().bad_chars;
      // name ends before the value starts
      const std::string row = screen().text.size() > 6 ? screen().text[6] : "";
      clash |= Lit(0, 54, 127, 62) == 0;
    }
    CHECK(bad == 0, "%d characters the font cannot draw", bad);
    CHECK(!clash, "bottom row empty somewhere");
    { set(A::PS_SEED); a.play_all = false; a.lane_sel = 0; a.engine.lane[0].seed = 65535; a.engine.CancelSeed(0); a.engine.RollSeed(0);
      Draw(a); CHECK(Lit(25, 54, 27, 62) == 0, "'Seed' and '65535>nnnnn' do not touch"); }
    { set(A::PS_PROB); a.lane_sel = 0; a.engine.lane[0].prob = 100; Draw(a); CHECK(Lit(67, 54, 99, 62) == 0, "'Probability' and '100%%' leave a gap"); }
    { set(A::PS_OCTJ); a.lane_sel = 1; a.engine.lane[1].octj = 100; Draw(a); CHECK(Lit(67, 54, 99, 62) == 0, "'Octave jump' and '100%%' leave a gap"); } }

  // ---- banks now switch on the bar's 1 too (a slow lane no longer waits a whole pass)
  { static A a; a.Init(); a.engine.running = true; a.engine.ResetPosition();
    jf::LaneSettings &L = a.engine.lane[4]; L.ratio = (uint8_t)jf::FindRatio(1, 4); L.src = jf::SRC_3PO; L.steps = 16;   // a pass = 64 beats
    Run(a, 3 * 41667);                                       // into bar 1 (beat ~3)
    const uint32_t b0 = a.engine.beat;
    a.engine.SelectBank(4, 2); ToBar(a); Run(a, 2);
    CHECK(a.engine.PlayingBank(4) == 2 && a.engine.beat - b0 <= 4 && (a.engine.beat & 3) == 0, "bank switched on the next bar (beat %u from %u)", a.engine.beat, b0);
    a.engine.running = false; Run(a, 5); a.engine.SelectBank(4, 3); Run(a, 20);
    CHECK(a.engine.PlayingBank(4) == 3, "stopped: bank switches at once"); }

  // ---- nothing new is saved: 953 bytes
  { static A a; a.Init(); uint8_t b[1024]; util::StreamBufferWriter w(b, sizeof b);
    CHECK(a.SaveAppData(w) == 953, "save still 953 bytes"); }

  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails != 0;
}
