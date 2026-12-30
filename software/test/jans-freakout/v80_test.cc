// v8.0: the PLAY knob layout. Left turn = the setting (always); left press = randomise that setting
// on the selection, inside musical limits; right knob: turn = pick lane 1-8, ALL, G1, G2, press =
// adjust (turn = value), press again = back to picking, hold (still) on one lane = G1 / G2 / none.
// Short Y on PLAY (v8.0) drops the setting to 0 on the selection, shape kept; Y again = back.
// g++ -std=c++17 -Istub -I.. v80_test.cc -o v80_test && ./v80_test
#include "HSApplication.h"
#define private public
#include "JansFreakout.h"
#undef private
#include <set>
#include <string>
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
typedef AppJansFreakout A;
static void Enc(A &a, bool left, int v) { UI::Event e{UI::EVENT_ENCODER, (uint16_t)(left ? OC::CONTROL_ENCODER_L : OC::CONTROL_ENCODER_R), v}; a.HandleEncoderEvent(e); }
static void Ev(A &a, UI::EventType t, int c) { UI::Event e{t, (uint16_t)c, 0}; a.HandleButtonEvent(e); }
static void Btn(A &a, int c) { Ev(a, UI::EVENT_BUTTON_DOWN, c); Ev(a, UI::EVENT_BUTTON_PRESS, c); }
static void HoldR(A &a) { Ev(a, UI::EVENT_BUTTON_DOWN, OC::CONTROL_BUTTON_R); Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_R); Ev(a, UI::EVENT_BUTTON_LONG_RELEASE, OC::CONTROL_BUTTON_R); }
static void Rnd(A &a) { Btn(a, OC::CONTROL_BUTTON_L); }
static void Run(A &a, long t) { OC::IOFrame f; for (long i = 0; i < t; ++i) a.Process(&f); }
static void ToBar(A &a) { OC::IOFrame f; uint32_t b = a.engine.beat; do { a.Process(&f); } while (a.engine.beat == b || (a.engine.beat & 3)); }
static bool Has(const char *t) { for (auto &r : screen().text) if (r.find(t) != std::string::npos) return true; return false; }
static int Lit(int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) n += screen().px[y][x] == '#'; return n; }
static void Draw(A &a) { screen().clear(); screen().bad_chars = 0; a.DrawMenu(); }
// ACID kit (1 GATE 3PO leader, 2 PITCH follows 1, 3-4 TRIG Euclid, 5-8 CV), on PLAY, picking lanes
static void Setup(A &a) { a.Init(); a.engine.LoadKit(1); a.ApplyScales(); a.engine.ResetPosition(); a.page = A::PAGE_PLAY; }
static void ToLane(A &a, int l) { a.play_all = false; a.play_grp = 0; a.lane_sel = (int8_t)l; }
static int Val(A &a, int ps, int t) { int mx; return a.PlayValue(ps, t, mx); }

int main() {
  // ---- 1. the knobs
  { static A a; Setup(a);
    CHECK(!a.play_adj && a.play_set == A::PS_SEED && a.lane_sel == 0, "opens picking lanes, on Seed, lane 1");
    // left turn: the setting, in both modes, selection untouched
    Enc(a, true, 1); CHECK(a.play_set == A::PS_DENS && a.lane_sel == 0, "left turn: next setting");
    Enc(a, true, -1); Enc(a, true, -1); CHECK(a.play_set == A::PS_FOCUS, "left turn wraps back to Focus");
    Enc(a, true, 1);
    // right turn while picking: lanes, values untouched
    uint8_t before[8]; for (int i = 0; i < 8; ++i) before[i] = a.engine.lane[i].prob;
    a.play_set = A::PS_PROB; for (int i = 0; i < 3; ++i) Enc(a, false, 1);
    bool same = true; for (int i = 0; i < 8; ++i) same &= a.engine.lane[i].prob == before[i];
    CHECK(a.lane_sel == 3 && same, "right turn while picking: lane 4, no value changed");
    Enc(a, false, 10); CHECK(a.lane_sel == 4, "a x10 turn picks one lane on (lane 5, %d)", a.lane_sel + 1);
    Enc(a, false, -10); Enc(a, false, -1);
    // right press: adjust; turn changes the value
    Btn(a, OC::CONTROL_BUTTON_R); CHECK(a.play_adj && a.lane_sel == 2, "right press: adjusting lane 3");
    Enc(a, false, -10); CHECK(a.engine.lane[2].prob == 90 && a.lane_sel == 2, "right turn adjusts: 100 -> 90 (%d)", a.engine.lane[2].prob);
    // left turn keeps adjusting the same lane
    Enc(a, true, 1); CHECK(a.play_set == A::PS_TIE && a.play_adj && a.lane_sel == 2, "left turn: Tie, still adjusting lane 3");
    const int ti = a.engine.lane[2].tie; Enc(a, false, 4); CHECK(a.engine.lane[2].tie == ti + 4, "and adjusts Tie");
    // left turn back: previous setting, mode kept (v8.0: A is the previous page)
    Enc(a, true, -1); CHECK(a.play_set == A::PS_PROB && a.play_adj, "left turn back: Probability, still adjusting");
    // right press again: picking; no default applied
    Btn(a, OC::CONTROL_BUTTON_R); CHECK(!a.play_adj && a.engine.lane[2].prob == 90, "press again: picking, value kept (no default)");
    // highlight: picking = plain name, lane inverted; adjusting = name inverted, lane inverted
    Draw(a); const int plain = Lit(0, 54, 66, 62); const int strip = Lit(33, 11, 46, 18);
    Btn(a, OC::CONTROL_BUTTON_R); Draw(a); const int inv = Lit(0, 54, 66, 62);
    CHECK(inv > plain + 300 && strip > 60 && Lit(33, 11, 46, 18) > 60, "name inverse only while adjusting (%d -> %d), lane inverted in both", plain, inv);
    // B leaves PLAY and comes back picking
    { int n = 0; do { Btn(a, OC::CONTROL_BUTTON_B); ++n; } while (a.page != A::PAGE_PLAY && n < 10); }
    CHECK(a.page == A::PAGE_PLAY && !a.play_adj && a.play_set == A::PS_PROB && a.lane_sel == 2, "B round: back picking, setting and lane kept");
    // hold right while picking or adjusting: group on one lane
    HoldR(a); CHECK(a.LaneGroup(2) == 1, "hold right while picking: G1");
    Btn(a, OC::CONTROL_BUTTON_R); HoldR(a); CHECK(a.LaneGroup(2) == 2 && a.play_adj, "hold right while adjusting: G2, still adjusting");
    HoldR(a); CHECK(a.LaneGroup(2) == 0, "and none");
    // hold left still mutes
    Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_L); CHECK(a.engine.lane[2].mute == 1, "hold left mutes");
    Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_L); CHECK(a.engine.lane[2].mute == 0, "and unmutes");
    // a long press of the left knob is the mute only: no randomise
    { const int p0 = a.engine.lane[2].prob; Ev(a, UI::EVENT_BUTTON_DOWN, OC::CONTROL_BUTTON_L); Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_L);
      Ev(a, UI::EVENT_BUTTON_LONG_RELEASE, OC::CONTROL_BUTTON_L);
      CHECK(a.engine.lane[2].prob == p0 && a.engine.lane[2].mute == 1, "hold left: mute, no randomise"); a.engine.lane[2].mute = 0; } }

  // ---- 2. randomise one lane: every setting stays inside its limits and always changes
  { static A a; Setup(a);
    struct Lim { int ps, lane, lo, hi; } lim[] = {
      { A::PS_DENS, 0, 1, 6 }, { A::PS_DRIFT, 0, 0, 50 }, { A::PS_PROB, 3, 40, 100 }, { A::PS_TIE, 2, 0, 60 },
      { A::PS_SLIDE, 1, 0, 80 }, { A::PS_REPEAT, 1, 0, 50 }, { A::PS_OCTJ, 1, 0, 50 },
      { A::PS_ENERGY, 0, 0, 100 }, { A::PS_CHAOS, 0, 0, 100 }, { A::PS_SPACE, 4, 0, 60 } };
    for (auto &L : lim) {
      a.play_set = (int8_t)L.ps; ToLane(a, L.lane);
      const int t = a.PlayTarget(L.ps, L.lane);
      int prev = Val(a, L.ps, t), lo = 999, hi = -1; bool in = true, changed = true, step5 = true;
      for (int k = 0; k < 400; ++k) { Run(a, 3 + k % 7); Rnd(a); const int v = Val(a, L.ps, t);
        in &= v >= L.lo && v <= L.hi; changed &= v != prev; prev = v; if (v < lo) lo = v; if (v > hi) hi = v;
        if (L.ps >= A::PS_ENERGY) step5 &= v % 5 == 0; }
      CHECK(in && changed && step5, "%s: 400 presses in %d..%d (in %d, always changed %d, 5 %% steps %d)", A::PlayName(L.ps), L.lo, L.hi, in, changed, step5);
      CHECK(lo <= L.lo + (L.hi - L.lo) / 10 && hi >= L.hi - (L.hi - L.lo) / 10, "%s: the whole range is used (%d..%d)", A::PlayName(L.ps), lo, hi);
    }
    // Loop: only OFF, 2, 4, 8, 16, all of them
    { a.play_set = A::PS_LOOP; ToLane(a, 2); std::set<int> seen; bool ok = true;
      for (int k = 0; k < 300; ++k) { Run(a, 5); Rnd(a); const int v = a.engine.lane[2].loop; seen.insert(v); ok &= v == 0 || v == 2 || v == 4 || v == 8 || v == 16; }
      CHECK(ok && seen.size() == 5, "Loop: only OFF/2/4/8/16, all used (%zu kinds)", seen.size()); }
    // X drop: one lane flips every press
    { a.play_set = A::PS_XDROP; ToLane(a, 5); bool flip = true; int x = a.engine.lane[5].xdrop;
      for (int k = 0; k < 20; ++k) { Rnd(a); flip &= a.engine.lane[5].xdrop == (x ^ 1); x = a.engine.lane[5].xdrop; }
      CHECK(flip, "X drop: one lane flips every press"); }
    // Density on a Euclid lane: not used, nothing changes
    { a.play_set = A::PS_DENS; ToLane(a, 2); const int d = a.engine.lane[2].density; Rnd(a);
      CHECK(a.engine.lane[2].density == d, "Density on a Euclid lane: untouched"); }
    // a follower's column randomises its leader
    { a.play_set = A::PS_PROB; ToLane(a, 1); const int p1 = a.engine.lane[1].prob; int changed = 0;
      for (int k = 0; k < 10; ++k) { const int p0 = a.engine.lane[0].prob; Rnd(a); changed += a.engine.lane[0].prob != p0; }
      CHECK(changed == 10 && a.engine.lane[1].prob == p1, "follower lane 2: lane 1's Probability moves (%d)", changed); } }

  // ---- 3. Seed: a roll that waits for the bar; locked lanes refuse
  { static A a; Setup(a); a.engine.running = true; Run(a, 20000); while ((a.engine.beat & 3) == 0) Run(a, 500);
    ToLane(a, 0); a.play_set = A::PS_SEED; const uint16_t s0 = a.engine.lane[0].seed;
    Rnd(a); CHECK(a.engine.SeedPending(0) && a.engine.lane[0].seed == s0, "left press on Seed: a roll waits");
    ToBar(a); CHECK(a.engine.lane[0].seed != s0, "lands on the bar");
    a.play_adj = true; Enc(a, false, -1); ToBar(a); CHECK(a.engine.lane[0].seed == s0, "undo by turning left (the seed history)");
    a.engine.lane[2].lock = 1; ToLane(a, 2); Rnd(a); CHECK(!a.engine.SeedPending(2), "a locked lane does not roll");
    // ALL: every unlocked leader rolls
    a.play_all = true; Rnd(a); int p = 0; for (int i = 0; i < 8; ++i) p += a.engine.SeedPending(i) && a.engine.LeaderOf(i) == i;
    CHECK(p == 6, "Seed on ALL: 6 leaders roll (follower and locked lane skipped, %d)", p); }

  // ---- 4. ALL and groups: each lane its own value; only the selection moves
  { static A a; Setup(a); a.play_set = A::PS_PROB; a.play_all = true;
    int differ = 0; bool in = true;
    for (int k = 0; k < 30; ++k) { Run(a, 7); Rnd(a); std::set<int> v; for (int i = 0; i < 8; ++i) { const int t = a.PlayTarget(A::PS_PROB, i); if (t == i) { v.insert(a.engine.lane[i].prob); in &= a.engine.lane[i].prob >= 40; } }
      differ += v.size() > 1; }
    CHECK(differ >= 28 && in, "ALL: lanes get different values (%d of 30 presses), all >= 40", differ);
    CHECK(a.engine.lane[1].prob == 100, "the follower lane's own Probability untouched");
    // Tie on ALL: lanes that do not use Tie stay
    a.play_set = A::PS_TIE; const int t5 = a.engine.lane[4].tie; Rnd(a); CHECK(a.engine.lane[4].tie == t5, "CV lane's Tie untouched on ALL");
    // a fresh shape afterwards: a turn moves every lane from its new value
    a.play_set = A::PS_PROB; a.play_adj = true; int pr[8]; for (int i = 0; i < 8; ++i) pr[i] = a.engine.lane[i].prob;
    Enc(a, false, -5); bool moved = true; for (int i = 0; i < 8; ++i) if (a.PlayTarget(A::PS_PROB, i) == i) moved &= a.engine.lane[i].prob == pr[i] - 5;
    CHECK(moved, "after a randomise, an ALL turn moves every lane from its new value");
    // G1 = lanes 3, 4: only they move
    a.play_all = false; a.play_grp_mask[0] = 0x0C; a.play_grp = 1; for (int i = 0; i < 8; ++i) pr[i] = a.engine.lane[i].prob;
    int moved3 = 0, outside = 0; for (int k = 0; k < 10; ++k) { Run(a, 5); const int p3 = a.engine.lane[2].prob, p4 = a.engine.lane[3].prob; Rnd(a);
      moved3 += (a.engine.lane[2].prob != p3) + (a.engine.lane[3].prob != p4); }
    for (int i = 0; i < 8; ++i) if (i != 2 && i != 3) outside += a.engine.lane[i].prob != pr[i];
    CHECK(moved3 >= 17 && outside == 0, "G1: lanes 3 and 4 move (%d of 20), others never (%d)", moved3, outside);
    // an empty group: nothing
    a.play_grp_mask[1] = 0; a.play_grp = 2; for (int i = 0; i < 8; ++i) pr[i] = a.engine.lane[i].prob; Rnd(a);
    bool none = true; for (int i = 0; i < 8; ++i) none &= a.engine.lane[i].prob == pr[i]; CHECK(none, "empty G2: nothing");
    // the randomise does not change the mode, the setting or the selection
    a.play_grp = 1; a.play_adj = false; Rnd(a); CHECK(!a.play_adj && a.play_set == A::PS_PROB && a.play_grp == 1, "mode, setting, selection kept"); }

  // ---- 5. macros: random amounts, exact undo by turning back
  { static A a; Setup(a); ToLane(a, 0); auto &G = a.engine.lane[0]; G.density = 2; G.prob = 60; G.tie = 10;
    a.play_set = A::PS_ENERGY; Rnd(a); const int amt = a.MacroAmount(0, 0);
    CHECK(amt > 0 && amt <= 100 && amt % 5 == 0, "Energy randomised to %d %%", amt);
    a.play_adj = true; for (int i = 0; i < amt / 5; ++i) Enc(a, false, -1);
    CHECK(a.MacroAmount(0, 0) == 0 && G.density == 2 && G.prob == 60 && G.tie == 10, "turn back to 0: exactly as before");
    // Space never past 60 %: Probability never below 40 on a lane at 100
    auto &C = a.engine.lane[4]; C.prob = 100; C.loop = 0; ToLane(a, 4); a.play_set = A::PS_SPACE; int minp = 100;
    for (int k = 0; k < 200; ++k) { Run(a, 3); Rnd(a); if (C.prob < minp) minp = C.prob; }
    CHECK(minp >= 40, "Space randomised 200 times: Probability never below 40 (%d)", minp); }

  // ---- 6. the numbers are random: CV noise and timing change them
  { static A a, b; Setup(a); Setup(b); a.play_set = b.play_set = A::PS_PROB; ToLane(a, 3); ToLane(b, 3);
    int diff = 0;                                         // the app reads the CV inputs every tick: feed two different noises
    for (int k = 0; k < 20; ++k) { for (int i = 0; i < 8; ++i) HS::mock_cv[i] = 3 + k; Run(a, 11); Rnd(a);
      for (int i = 0; i < 8; ++i) HS::mock_cv[i] = 40 - k;
      Run(b, 11); Rnd(b); diff += a.engine.lane[3].prob != b.engine.lane[3].prob; }
    memset(HS::mock_cv, 0, sizeof HS::mock_cv);
    CHECK(diff >= 15, "different CV noise: different values (%d of 20)", diff); }

  // ---- 8. short Y on PLAY: drop to 0 on the selection, shape kept, Y again = back
  { static A a; Setup(a); auto Y = [&]() { Btn(a, OC::CONTROL_BUTTON_Y); };
    // one lane, adjusting
    a.play_set = A::PS_PROB; ToLane(a, 2); a.play_adj = true; a.engine.lane[2].prob = 100;
    Y(); CHECK(a.engine.lane[2].prob == 0 && a.page == A::PAGE_PLAY && a.play_adj, "Y: lane 3 Probability 0, still on PLAY adjusting");
    Draw(a); CHECK(Has("0%") && screen().bad_chars == 0, "bottom row shows 0%%");
    Y(); CHECK(a.engine.lane[2].prob == 100, "Y again: back to 100");
    Y(); Enc(a, false, 5); CHECK(a.engine.lane[2].prob == 5, "drop, then turn up: 5");
    Y(); CHECK(a.engine.lane[2].prob == 0, "Y: a new drop from 5"); Y(); CHECK(a.engine.lane[2].prob == 5, "Y again: back to 5");
    // while picking it acts too
    a.play_adj = false; Y(); CHECK(a.engine.lane[2].prob == 0 && !a.play_adj, "picking: Y drops too, mode kept"); Y();
    // a new selection starts a new drop; the old lane stays where it was
    Y(); ToLane(a, 3); const int p4 = a.engine.lane[3].prob; Y();
    CHECK(a.engine.lane[3].prob == 0 && a.engine.lane[2].prob == 0, "lane 4 dropped (was %d), lane 3 stays at 0", p4);
    Y(); CHECK(a.engine.lane[3].prob == p4 && a.engine.lane[2].prob == 0, "Y again: only lane 4 comes back");
    a.engine.lane[2].prob = 100;
    // ALL: every lane pinned at 0, turning up brings the shape back
    const int want[8] = { 80, 0, 50, 20, 100, 90, 70, 40 };   // lane 2 follows lane 1
    for (int i = 0; i < 8; ++i) if (i != 1) a.engine.lane[i].prob = (uint8_t)want[i];
    a.play_all = true; a.play_adj = true; Y();
    bool all0 = true; for (int i = 0; i < 8; ++i) all0 &= a.engine.lane[i].prob == 0 || i == 1; CHECK(all0, "ALL: every lane at 0");
    for (int i = 0; i < 20; ++i) Enc(a, false, 1);
    CHECK(a.engine.lane[4].prob == 20 && a.engine.lane[5].prob == 10 && a.engine.lane[0].prob == 0 && a.engine.lane[7].prob == 0,
          "up 20: the top lanes rise first (%d %d %d)", a.engine.lane[4].prob, a.engine.lane[5].prob, a.engine.lane[0].prob);
    for (int i = 0; i < 80; ++i) Enc(a, false, 1);
    bool shape = true; for (int i = 0; i < 8; ++i) if (i != 1) shape &= a.engine.lane[i].prob == want[i];
    CHECK(shape, "up 100: every lane back to its own value, the squashed lanes too");
    Y(); Y(); shape = true; for (int i = 0; i < 8; ++i) if (i != 1) shape &= a.engine.lane[i].prob == want[i];
    CHECK(shape, "ALL: Y, Y = back exactly");
    // squashed first, then dropped: turning up still restores the shape from before the squash
    for (int i = 0; i < 60; ++i) Enc(a, false, -1);
    Y();
    for (int i = 0; i < 100; ++i) Enc(a, false, 1);
    shape = true; for (int i = 0; i < 8; ++i) if (i != 1) shape &= a.engine.lane[i].prob == want[i];
    CHECK(shape, "turned down 60, dropped, turned up 100: the original shape");
    // a group: only its lanes
    a.play_all = false; a.play_grp_mask[0] = 0x0C; a.play_grp = 1; Y();
    CHECK(a.engine.lane[2].prob == 0 && a.engine.lane[3].prob == 0 && a.engine.lane[0].prob == 80 && a.engine.lane[4].prob == 100, "G1: lanes 3, 4 only");
    Y(); CHECK(a.engine.lane[2].prob == 50 && a.engine.lane[3].prob == 20, "G1: Y again = back");
    a.play_grp = 0; ToLane(a, 0);
    // Loop drops to OFF; Seed and X drop: nothing
    a.play_set = A::PS_LOOP; a.engine.lane[0].loop = 8; Y(); CHECK(a.engine.lane[0].loop == 0, "Loop: OFF"); Y(); CHECK(a.engine.lane[0].loop == 8, "back to 8");
    a.play_set = A::PS_SEED; const uint16_t sd = a.engine.lane[0].seed; Y(); CHECK(!a.engine.SeedPending(0) && a.engine.lane[0].seed == sd, "Seed: nothing");
    a.play_set = A::PS_XDROP; a.engine.lane[0].xdrop = 1; Y(); CHECK(a.engine.lane[0].xdrop == 1, "X drop: nothing");
    // a macro: 0 = the settings it started from, Y again = the amount and settings back exactly
    a.play_set = A::PS_ENERGY; auto &G = a.engine.lane[0]; G.density = 2; G.prob = 60; G.tie = 10; a.MacroSet(0, 0, 50);
    const int d50 = G.density, p50 = G.prob, t50 = G.tie;
    Y(); CHECK(a.MacroAmount(0, 0) == 0 && G.density == 2 && G.prob == 60 && G.tie == 10, "Energy: Y = the start settings");
    Y(); CHECK(a.MacroAmount(0, 0) == 50 && G.density == d50 && G.prob == p50 && G.tie == t50, "Y again: 50 %% exactly");
    // hold Y is still FREAKOUT and drops nothing
    a.play_set = A::PS_PROB; G.prob = 70; a.engine.running = true; Run(a, 100);   // FREAKOUT stamps the clock
    Ev(a, UI::EVENT_BUTTON_DOWN, OC::CONTROL_BUTTON_Y); Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_Y); Ev(a, UI::EVENT_BUTTON_LONG_RELEASE, OC::CONTROL_BUTTON_Y);
    CHECK(a.engine.freakout_at && G.prob == 70, "hold Y: FREAKOUT, Probability untouched");
    // off PLAY a short Y changes nothing
    a.page = A::PAGE_LANE; a.lane_page = A::LP_PATTERN; a.cursor = 0; Y();
    CHECK(G.prob == 70 && a.page == A::PAGE_LANE && a.lane_page == A::LP_PATTERN, "PATTERN page: short Y changes nothing");
    a.page = A::PAGE_GLOBAL; Y(); CHECK(a.page == A::PAGE_GLOBAL, "GLOBAL: nothing"); }

  // ---- 7. screens, save, version
  { static A a; Setup(a); a.play_grp_mask[0] = 0x0C; int bad = 0;
    for (int ps = 0; ps < A::PS_COUNT; ++ps) for (int sel = 0; sel < 11; ++sel) for (int m = 0; m < 2; ++m) {
      a.play_set = (int8_t)ps; a.play_all = sel == 8; a.play_grp = (int8_t)(sel > 8 ? sel - 8 : 0); if (sel < 8) a.lane_sel = (int8_t)sel;
      a.play_adj = m; Rnd(a); Draw(a); bad += screen().bad_chars; }
    CHECK(bad == 0, "%d characters the font cannot draw", bad);
    uint8_t b[1024]; memset(b, 0, sizeof b); util::StreamBufferWriter w(b, sizeof b); CHECK(a.SaveAppData(w) == 953, "save still 953 bytes");
    a.page = A::PAGE_GLOBAL; Draw(a); CHECK(Has("v" JF_APP_VERSION) && screen().bad_chars == 0, "GLOBAL shows the version");
    CHECK(Lit(125, 46, 127, 54) == 0, "v8.3: SAVE v8.3 ends before x 125"); }

  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails != 0;
}
