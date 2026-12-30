// v7.9: PLAY page lane groups (G1, G2: hold right in lane mode cycles a lane none -> G1 -> G2 -> none;
// the left knob goes lanes 1-8, ALL, G1, G2) and three macros at the end of the PLAY list
// (Energy, Chaos, Space) that move several settings with one turn and undo exactly.
// g++ -std=c++17 -Istub -I.. v79_test.cc -o v79_test && ./v79_test
#include "HSApplication.h"
#define private public
#include "JansFreakout.h"
#undef private
#include <vector>
#include <string>
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
typedef AppJansFreakout A;
static void Enc(A &a, bool left, int v) { UI::Event e{UI::EVENT_ENCODER, (uint16_t)(left ? OC::CONTROL_ENCODER_L : OC::CONTROL_ENCODER_R), v}; a.HandleEncoderEvent(e); }
static void Ev(A &a, UI::EventType t, int c) { UI::Event e{t, (uint16_t)c, 0}; a.HandleButtonEvent(e); }
static void Btn(A &a, int c) { Ev(a, UI::EVENT_BUTTON_DOWN, c); Ev(a, UI::EVENT_BUTTON_PRESS, c); }
static void HoldR(A &a) { Ev(a, UI::EVENT_BUTTON_DOWN, OC::CONTROL_BUTTON_R); Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_R); Ev(a, UI::EVENT_BUTTON_LONG_RELEASE, OC::CONTROL_BUTTON_R); }
static void Run(A &a, long t) { OC::IOFrame f; for (long i = 0; i < t; ++i) a.Process(&f); }
static void ToBar(A &a) { OC::IOFrame f; uint32_t b = a.engine.beat; do { a.Process(&f); } while (a.engine.beat == b || (a.engine.beat & 3)); }
static bool Has(const char *t) { for (auto &r : screen().text) if (r.find(t) != std::string::npos) return true; return false; }
static int Lit(int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) n += screen().px[y][x] == '#'; return n; }
static void Draw(A &a) { screen().clear(); screen().bad_chars = 0; a.DrawMenu(); }
// PLAY page, ACID kit (1 GATE 3PO leader, 2 PITCH follows 1, 3-4 TRIG Euclid, 5-8 CV Euclid OFF), knob on lanes
static void Setup(A &a) { a.Init(); a.engine.LoadKit(1); a.engine.lane[3].prob = 60;   // the v7.9 ACID kit (v8.3: lane 4 at 100)
  a.ApplyScales(); a.engine.ResetPosition(); a.page = A::PAGE_PLAY; a.play_adj = true; }
static void ToLane(A &a, int l) { a.play_all = false; a.play_grp = 0; a.lane_sel = (int8_t)l; }
static void Turn(A &a, int n) { for (int i = 0; i < (n < 0 ? -n : n); ++i) Enc(a, false, n > 0 ? 1 : -1); }

int main() {
  // =================== GROUPS ===================
  // ---- 1. v8.0: the right knob (picking) goes lanes 1-8, ALL, G1, G2, held at the ends
  { static A a; Setup(a); a.play_adj = false;
    for (int i = 0; i < 7; ++i) Enc(a, false, 1);
    CHECK(a.lane_sel == 7 && !a.play_all && !a.play_grp, "lane 8");
    Enc(a, false, 1); CHECK(a.play_all && !a.play_grp, "then ALL");
    Enc(a, false, 1); CHECK(!a.play_all && a.play_grp == 1, "then G1");
    Enc(a, false, 1); CHECK(!a.play_all && a.play_grp == 2, "then G2");
    Enc(a, false, 1); CHECK(a.play_grp == 2, "held at G2");
    Draw(a); CHECK(Has("G2") && Has("EMPTY") && screen().bad_chars == 0, "empty G2 says 'G2 EMPTY': '%s'", screen().text[7].c_str());
    Enc(a, false, -1); CHECK(a.play_grp == 1, "back to G1");
    Enc(a, false, -1); CHECK(a.play_all && !a.play_grp, "back to ALL");
    Enc(a, false, -1); CHECK(!a.play_all && !a.play_grp && a.lane_sel == 7, "back to lane 8");
    for (int i = 0; i < 12; ++i) Enc(a, false, -1);
    CHECK(a.lane_sel == 0, "held at lane 1"); }

  // ---- 2. hold right in lane mode cycles the selected lane none -> G1 -> G2 -> none
  { static A a; Setup(a); ToLane(a, 3);
    const int pr = a.engine.lane[3].prob;
    HoldR(a); CHECK(a.LaneGroup(3) == 1 && a.play_grp_mask[0] == 0x08 && a.play_grp_mask[1] == 0, "hold: lane 4 -> G1");
    HoldR(a); CHECK(a.LaneGroup(3) == 2 && a.play_grp_mask[0] == 0 && a.play_grp_mask[1] == 0x08, "hold: G1 -> G2 (in one group only)");
    HoldR(a); CHECK(a.LaneGroup(3) == 0 && a.play_grp_mask[0] == 0 && a.play_grp_mask[1] == 0, "hold: G2 -> none");
    CHECK(a.engine.lane[3].prob == pr && !a.engine.SeedPending(3), "a hold changes no setting (no right-press default)");
    // v8.0: on a single lane in either mode; not on ALL or a group
    a.play_adj = false; HoldR(a); CHECK(a.LaneGroup(3) == 1, "v8.0: hold right works while picking too");
    HoldR(a); HoldR(a); CHECK(a.LaneGroup(3) == 0, "and cycles back to none");
    a.play_adj = true; a.play_all = true; HoldR(a); CHECK(!a.play_grp_mask[0] && !a.play_grp_mask[1], "on ALL: nothing");
    a.play_all = false; a.play_grp = 1; HoldR(a); CHECK(!a.play_grp_mask[0] && !a.play_grp_mask[1], "on G1: nothing");
    // a turn while held is the firmware's coarse mode (no LONG_PRESS); a long release alone does nothing
    ToLane(a, 3); Ev(a, UI::EVENT_BUTTON_LONG_RELEASE, OC::CONTROL_BUTTON_R); CHECK(a.LaneGroup(3) == 0, "long release alone: nothing");
    // the lane pages keep their own hold-right (type a seed on PATTERN's Seed row)
    a.page = A::PAGE_LANE; a.lane_page = A::LP_SOUND; a.cursor = 0; HoldR(a);
    CHECK(!a.play_grp_mask[0] && !a.play_grp_mask[1] && !a.SeedEntry(), "hold right on SOUND: nothing (no group change)"); }

  // ---- 3. acting on a group: only its lanes, shape kept, followers once
  { static A a; Setup(a);
    ToLane(a, 2); HoldR(a); ToLane(a, 3); HoldR(a);                     // G1 = lanes 3, 4
    ToLane(a, 5); HoldR(a); HoldR(a); ToLane(a, 6); HoldR(a); HoldR(a); // G2 = lanes 6, 7
    CHECK(a.play_grp_mask[0] == 0x0C && a.play_grp_mask[1] == 0x60, "groups set (%02x %02x)", a.play_grp_mask[0], a.play_grp_mask[1]);
    a.play_set = A::PS_PROB; a.play_grp = 1; a.play_all = false;
    int before[8]; for (int i = 0; i < 8; ++i) before[i] = a.engine.lane[i].prob;   // lane 4 = 60, others 100
    Turn(a, -30);
    CHECK(a.engine.lane[2].prob == 70 && a.engine.lane[3].prob == 30, "G1 -30: 100->70, 60->30 (%d %d)", a.engine.lane[2].prob, a.engine.lane[3].prob);
    bool others = true; for (int i = 0; i < 8; ++i) if (i != 2 && i != 3) others &= a.engine.lane[i].prob == before[i];
    CHECK(others, "lanes outside G1 untouched");
    Turn(a, -80); CHECK(a.engine.lane[2].prob == 0 && a.engine.lane[3].prob == 0, "both pinned at 0");
    Turn(a, 80); CHECK(a.engine.lane[2].prob == 80 && a.engine.lane[3].prob == 40, "turn back from the pin: the 40 gap returns (%d %d)", a.engine.lane[2].prob, a.engine.lane[3].prob);
    // the screen: underlines under exactly the G1 lanes, no lane inverted in the strip, a small 1 / 2 on grouped lanes
    Draw(a); int under = 0; for (int i = 0; i < 8; ++i) under |= (Lit(i * 16 + 2, 51, i * 16 + 13, 51) == 12) << i;
    CHECK(under == 0x0C, "underlines under G1's lanes (%02x)", under);
    CHECK(Lit(33, 11, 46, 18) < 40, "no lane inverted on a group");
    CHECK(Has("G1") && !Has("EMPTY") && screen().bad_chars == 0, "bottom row says G1");
    // small digits: lane 3 (x 32) shows the raised 1, lane 6 (x 80) the raised 2, lane 1 keeps its type letter
    CHECK(screen().px[12][43] == '#' && screen().px[16][42] == '#' && screen().px[16][44] == '#' && screen().px[18][43] != '#', "lane 3: small 1 in rows 12-16");
    CHECK(screen().px[12][90] == '#' && screen().px[14][91] == '#' && screen().px[15][90] == '#' && screen().px[16][92] == '#', "lane 6: small 2");
    CHECK(Has("1G") && Has("2P"), "ungrouped lanes keep their type letter: '%s'", screen().text[1].c_str());
    // the lane pages still show type letters
    a.page = A::PAGE_LANE; a.lane_page = A::LP_SOUND; Draw(a); CHECK(Has("3T") && Has("6C"), "lane page strip: '3T', '6C' ('%s')", screen().text[1].c_str());
    a.page = A::PAGE_PLAY;
    // a group holding a leader and its follower moves the leader once
    a.play_grp_mask[0] = 0x03; a.play_grp = 1; { int8_t t[8]; const int n = a.PlayTargets(t); CHECK(n == 1 && t[0] == 0, "G1 = lanes 1, 2: Probability acts on lane 1 once (%d)", n); }
    // hold left on a group mutes nothing
    Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_L); bool m = false; for (int i = 0; i < 8; ++i) m |= a.engine.lane[i].mute; CHECK(!m, "hold left on G1 mutes nothing");
    // Seed on a group: those lanes roll (on the bar), the others do not
    a.play_grp_mask[0] = 0x0C; a.play_grp_mask[1] = 0x60; a.play_grp = 2; a.play_set = A::PS_SEED;
    a.engine.running = true; Run(a, 20000); while ((a.engine.beat & 3) == 0) Run(a, 500);
    Enc(a, false, 1);
    int pend = 0; for (int i = 0; i < 8; ++i) pend |= a.engine.SeedPending(i) << i;
    CHECK(pend == 0x60, "G2 Seed: lanes 6 and 7 wait for the bar (%02x)", pend);
    ToBar(a); pend = 0; for (int i = 0; i < 8; ++i) pend |= a.engine.SeedPending(i) << i; CHECK(pend == 0, "landed on the bar");
    // X drop on a group toggles each lane
    a.play_set = A::PS_XDROP; a.play_grp = 1; Enc(a, false, 1);
    CHECK(a.engine.lane[2].xdrop && a.engine.lane[3].xdrop && !a.engine.lane[5].xdrop, "X drop on G1: lanes 3, 4");
    // an empty group does nothing
    a.play_grp_mask[1] = 0; a.play_grp = 2; a.play_set = A::PS_PROB; int pb[8]; for (int i = 0; i < 8; ++i) pb[i] = a.engine.lane[i].prob;
    Turn(a, -10); Btn(a, OC::CONTROL_BUTTON_L); bool same = true; for (int i = 0; i < 8; ++i) same &= a.engine.lane[i].prob == pb[i];
    CHECK(same, "empty G2: a turn and a randomise change nothing");
    // groups stay when you leave PLAY and come back; FREAKOUT still rolls every unlocked lane
    a.play_grp_mask[1] = 0x60; { int n = 0; do { Btn(a, OC::CONTROL_BUTTON_B); ++n; } while (a.page != A::PAGE_PLAY && n < 10); }
    CHECK(a.page == A::PAGE_PLAY && a.play_grp_mask[0] == 0x0C && a.play_grp_mask[1] == 0x60, "groups kept after leaving PLAY");
    Ev(a, UI::EVENT_BUTTON_DOWN, OC::CONTROL_BUTTON_Y); Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_Y); Ev(a, UI::EVENT_BUTTON_LONG_RELEASE, OC::CONTROL_BUTTON_Y);
    pend = 0; for (int i = 0; i < 8; ++i) pend += a.engine.SeedPending(i) && a.engine.LeaderOf(i) == i;
    CHECK(pend == 7, "FREAKOUT: all 7 leaders (%d)", pend);
    // v8.2 (save format 9): the groups are saved, 953 bytes
    uint8_t b[1024]; memset(b, 0, sizeof b); util::StreamBufferWriter w(b, sizeof b); const size_t n = a.SaveAppData(w);
    static A r; r.Init(); util::StreamBufferReader rd(b, n); r.RestoreAppData(rd);
    CHECK(n == 953 && r.play_grp_mask[0] == a.play_grp_mask[0] && r.play_grp_mask[1] == a.play_grp_mask[1], "groups saved, 953 bytes (%zu)", n); }

  // ---- 3b. Y: a short press keeps the page, mode, setting, selection and groups everywhere (v8.0: on PLAY it
  // drops the value to 0, tested in v80_test; elsewhere it only cancels typing a seed); hold on PLAY = FREAKOUT
  { static A a; Setup(a); a.play_set = A::PS_PROB; a.lane_sel = 3; a.play_grp_mask[0] = 0x0C;
    struct { int page, lp; } where[] = { { A::PAGE_LANE, A::LP_SOUND }, { A::PAGE_LANE, A::LP_PATTERN }, { A::PAGE_LANE, A::LP_MOD },
      { A::PAGE_LANE, A::LP_SCOPE }, { A::PAGE_PLAY, 0 }, { A::PAGE_CV, 0 }, { A::PAGE_GLOBAL, 0 } };
    for (auto &w : where) for (int m = 0; m < 2; ++m) {
      a.page = (int8_t)w.page; a.lane_page = (int8_t)w.lp; a.lane_sel = w.lp == A::LP_SCOPE ? 4 : 3; a.play_adj = m; a.cursor = 1; a.isEditing = false;
      const int ps = a.play_set, ls = a.lane_sel, cur = a.cursor; const uint8_t g = a.play_grp_mask[0];
      Btn(a, OC::CONTROL_BUTTON_Y);
      CHECK(a.page == w.page && a.lane_page == w.lp && a.play_adj == (bool)m && a.play_set == ps && a.lane_sel == ls && a.cursor == cur
            && a.play_grp_mask[0] == g && !a.engine.freakout_at, "short Y on page %d/%d: page, mode, setting, lane, groups kept", w.page, w.lp); }
    // a FREAKOUT hold let go early is a short press: still on PLAY, nothing rolled
    a.page = A::PAGE_PLAY; a.play_adj = true; Btn(a, OC::CONTROL_BUTTON_Y);
    int p = 0; for (int i = 0; i < 8; ++i) p += a.engine.SeedPending(i);
    CHECK(a.page == A::PAGE_PLAY && a.play_adj && p == 0, "Y let go early on PLAY: stays, no roll");
    // a short Y cancels typing a seed and stays on the PATTERN page
    a.page = A::PAGE_LANE; a.lane_page = A::LP_PATTERN; a.lane_sel = 0;
    { int8_t l[A::P_COUNT]; const int n = a.BuildList(0, l); for (int k = 0; k < n; ++k) if (l[k] == A::P_SEED) a.cursor = (int8_t)k; }
    HoldR(a); CHECK(a.SeedEntry(), "typing a seed");
    Btn(a, OC::CONTROL_BUTTON_Y); CHECK(!a.SeedEntry() && a.page == A::PAGE_LANE && a.lane_page == A::LP_PATTERN && !a.engine.SeedPending(0), "short Y: cancels typing, same page"); }

  // =================== MACROS ===================
  // ---- 4. Energy on the 3PO gate lane: Density -> 7, Probability -> 100, Tie -> 50; exact undo
  { static A a; Setup(a); ToLane(a, 0); a.play_set = A::PS_ENERGY;
    auto &L = a.engine.lane[0]; L.density = 2; L.prob = 60; L.tie = 10;
    Enc(a, false, 1);
    CHECK(a.MacroAmount(0, 0) == 5 && L.density == 2 && L.prob == 62 && L.tie == 12, "5 %%: DN 2, PB 62, TI 12 (%d %d %d)", L.density, L.prob, L.tie);
    Turn(a, 9); CHECK(a.MacroAmount(0, 0) == 50 && L.density == 4 && L.prob == 80 && L.tie == 30, "50 %%: DN 4, PB 80, TI 30 (%d %d %d)", L.density, L.prob, L.tie);
    Turn(a, 30); CHECK(a.MacroAmount(0, 0) == 100 && L.density == 7 && L.prob == 100 && L.tie == 50, "100 %%: DN 7, PB 100, TI 50 (%d %d %d)", L.density, L.prob, L.tie);
    Draw(a); CHECK(Has("Energy") && Has("100%") && screen().bad_chars == 0, "bottom row 'Energy 100%%'");
    CHECK(Lit(5, 32, 10, 47) == 96, "full bar for lane 1");
    Turn(a, -20); CHECK(a.MacroAmount(0, 0) == 0 && L.density == 2 && L.prob == 60 && L.tie == 10, "back to 0: exactly as before (%d %d %d)", L.density, L.prob, L.tie);
    Turn(a, -3); CHECK(a.MacroAmount(0, 0) == 0 && L.density == 2 && L.prob == 60, "below 0: nothing");
    Turn(a, 7); Turn(a, -7);
    CHECK(a.MacroAmount(0, 0) == 0 && L.density == 2 && L.prob == 60 && L.tie == 10, "up 7, down 7: back to the start");
    // an aim the setting is already past is left alone
    L.tie = 70; Turn(a, 20); CHECK(L.tie == 70 && L.prob == 100, "Tie 70 stays 70 under Energy");
    Turn(a, -20); CHECK(L.tie == 70 && L.prob == 60, "and back");
    // the follower column acts on its leader (and shows its amount)
    ToLane(a, 1); Turn(a, 2); CHECK(a.MacroAmount(0, 0) == 10 && L.prob == 64, "follower lane 2: Energy on lane 1 (%d)", L.prob);
    Draw(a); CHECK(Has("10%"), "follower shows its leader's 10%%"); Turn(a, -2);
    // Euclid TRIG lane: Density untouched, Probability and Tie move; CV lane: no Tie
    ToLane(a, 3); auto &T = a.engine.lane[3]; const int d3 = T.density; T.tie = 0;
    Turn(a, 20); CHECK(T.density == d3 && T.prob == 100 && T.tie == 50, "TRIG Euclid: PB 60->100, TI 0->50, DN untouched");
    ToLane(a, 4); auto &C = a.engine.lane[4]; C.prob = 50; C.tie = 0;
    Turn(a, 20); CHECK(C.prob == 100 && C.tie == 0, "CV lane: PB moves, no Tie"); }

  // ---- 5. Chaos: Drift on its own 3PO pattern, Octave jump -> 60 and Repeat -> 40 on pitch lanes
  { static A a; Setup(a); a.play_set = A::PS_CHAOS;
    CHECK(a.PlayTarget(A::PS_CHAOS, 0) == 0 && a.PlayTarget(A::PS_CHAOS, 1) == 1 && a.PlayTarget(A::PS_CHAOS, 2) < 0 && a.PlayTarget(A::PS_CHAOS, 4) < 0,
          "Chaos: lane 1 (3PO), lane 2 (pitch); not Euclid TRIG or plain CV");
    auto &G = a.engine.lane[0], &P = a.engine.lane[1];
    G.drift = 0; P.octj = 10; P.repeat = 15;
    ToLane(a, 0); Turn(a, 20); CHECK(G.drift == 100 && P.octj == 10 && P.repeat == 15, "lane 1: Drift 100 only");
    ToLane(a, 1); Turn(a, 10); CHECK(P.octj == 35 && P.repeat == 27 && G.drift == 100, "lane 2 at 50 %%: OJ 35, RP 27, Drift not touched (%d %d)", P.octj, P.repeat);
    Turn(a, 10); CHECK(P.octj == 60 && P.repeat == 40, "100 %%: OJ 60, RP 40");
    Turn(a, -20); CHECK(P.octj == 10 && P.repeat == 15, "back exactly");
    P.octj = 80; Turn(a, 20); CHECK(P.octj == 80 && P.repeat == 40, "OJ 80 stays, RP rises");
    Draw(a); CHECK(Lit(39, 46, 40, 47) == 4 && Lit(36, 48, 43, 48) == 0, "a dot under lane 3 (Chaos not used there)"); }

  // ---- 6. Space: Probability -> 0, Loop shorter toward 4; Loop OFF starts from the pattern length
  { static A a; Setup(a); a.play_set = A::PS_SPACE;
    auto &G = a.engine.lane[0]; G.prob = 100; G.loop = 0;             // 16-step 3PO, Loop OFF
    ToLane(a, 0);
    Turn(a, 1); CHECK(G.prob == 95 && G.loop == 16, "5 %%: PB 95, Loop OFF -> 16 (the pattern length) (%d %d)", G.prob, G.loop);
    Turn(a, 9); CHECK(G.prob == 50 && G.loop == 10, "50 %%: PB 50, Loop 10 (%d %d)", G.prob, G.loop);
    Turn(a, 10); CHECK(G.prob == 0 && G.loop == 4, "100 %%: PB 0, Loop 4");
    Draw(a); CHECK(Has("Space") && Has("100%"), "bottom row 'Space 100%%'");
    Turn(a, -20); CHECK(G.prob == 100 && G.loop == 0, "back to 0: Loop OFF again, PB 100");
    G.loop = 8; Turn(a, 20); CHECK(G.loop == 4, "Loop 8 -> 4"); Turn(a, -20); CHECK(G.loop == 8, "back to 8");
    G.steps = 3; G.rot = 0; G.loop = 0; Turn(a, 20); CHECK(G.loop == 3 && G.prob == 0, "3-step pattern: loop 3, never lengthened");
    Turn(a, -20); CHECK(G.loop == 0, "back to OFF");
    ToLane(a, 4); auto &C = a.engine.lane[4]; C.loop = 0; Turn(a, 1);   // CV lane, Euclid OFF (steps 0): 16
    CHECK(C.loop == 16, "Euclid OFF lane: Loop starts at 16 (%d)", C.loop); Turn(a, -1); CHECK(C.loop == 0, "back to OFF"); }

  // ---- 7. editing a setting elsewhere starts the macro fresh; undo in reverse order works
  { static A a; Setup(a); ToLane(a, 0); auto &G = a.engine.lane[0]; G.density = 2; G.prob = 60; G.tie = 10;
    a.play_set = A::PS_ENERGY; Turn(a, 10);                             // 50 %: PB 80
    G.prob = 70;                                                         // edited on the PATTERN page
    CHECK(a.MacroAmount(0, 0) == 0, "an outside edit: Energy reads 0");
    Draw(a); CHECK(Has("Energy") && Has(" 0%"), "shown as 0%%");
    Turn(a, 2); CHECK(G.prob == 73 && G.density == 4, "next turn starts from now: PB 70 -> 73 (%d), DN from 4 (%d)", G.prob, G.density);
    Turn(a, -2); CHECK(G.prob == 70 && G.density == 4 && G.tie == 30, "back to the edited values, not the old start");
    // Energy 50 %, then Space 50 % (Energy reads 0), Space back to 0: Energy reads 50 % again
    G.density = 2; G.prob = 60; G.tie = 10; G.loop = 0; a.macro_amt[0][0] = 0; a.macro_amt[2][0] = 0;
    a.play_set = A::PS_ENERGY; Turn(a, 10); CHECK(a.MacroAmount(0, 0) == 50 && G.prob == 80, "Energy 50 %%");
    a.play_set = A::PS_SPACE; Turn(a, 10); CHECK(a.MacroAmount(2, 0) == 50 && a.MacroAmount(0, 0) == 0 && G.prob == 40, "Space 50 %% on top: PB 40, Energy reads 0");
    Turn(a, -10); CHECK(G.prob == 80 && G.loop == 0 && a.MacroAmount(0, 0) == 50, "Space back to 0: Energy 50 %% again");
    a.play_set = A::PS_ENERGY; Turn(a, -10); CHECK(G.density == 2 && G.prob == 60 && G.tie == 10, "Energy back: the very start");
    // a kit load clears it
    Turn(a, 10); a.engine.LoadKit(1); CHECK(a.MacroAmount(0, 0) == 0, "kit load: Energy reads 0");
    // x10 coarse turn: 50 % at a click
    ToLane(a, 0); Enc(a, false, 10); CHECK(a.MacroAmount(0, 0) == 50, "a x10 turn moves 50 %% (%d)", a.MacroAmount(0, 0)); }

  // ---- 8. macros on ALL and on a group: every lane moves together, and back exactly
  { static A a; Setup(a); a.play_set = A::PS_ENERGY;
    uint8_t base[8][3]; for (int i = 0; i < 8; ++i) a.MacroGet(0, i, base[i]);
    a.play_all = true; Turn(a, 10);
    int8_t t[8]; const int n = a.PlayTargets(t); bool all50 = n == 7; for (int k = 0; k < n; ++k) all50 &= a.MacroAmount(0, t[k]) == 50;
    CHECK(all50, "ALL: 7 leaders at 50 %% (%d)", n);
    CHECK(a.engine.lane[3].prob == 80 && a.engine.lane[4].prob == 100, "lane 4 PB 60 -> 80, lane 5 PB 100 stays");
    Turn(a, 20); Turn(a, -30);
    bool back = true; for (int i = 0; i < 8; ++i) { uint8_t v[3]; a.MacroGet(0, i, v); back &= v[0] == base[i][0] && v[1] == base[i][1] && v[2] == base[i][2]; }
    CHECK(back, "ALL up, then down to 0: every lane exactly as it was");
    // on G1 = lanes 3, 4 only
    a.play_all = false; a.play_grp_mask[0] = 0x0C; a.play_grp = 1; Turn(a, 20);
    CHECK(a.MacroAmount(0, 2) == 100 && a.MacroAmount(0, 3) == 100 && a.MacroAmount(0, 0) == 0 && a.MacroAmount(0, 4) == 0, "G1: lanes 3, 4 only");
    Turn(a, -20); CHECK(a.MacroAmount(0, 2) == 0 && a.engine.lane[3].prob == 60, "G1 back down: back to the start");
    // Space on ALL: Loop OFF lanes come back to OFF
    a.play_set = A::PS_SPACE; a.play_grp = 0; a.play_all = true; Turn(a, 20); Turn(a, -20);
    bool off = true; for (int i = 0; i < 8; ++i) off &= a.engine.lane[i].loop == 0;
    CHECK(off, "Space on ALL and back: every Loop OFF again"); }

  // ---- 9. it really plays: Energy adds hits, Space at 100 % silences a lane
  { static A a; Setup(a); a.engine.running = true; ToLane(a, 0); a.engine.lane[0].density = 1; Run(a, 3000);
    uint32_t g0, ac, ti; int len, pos; a.engine.PatternOf(0, g0, ac, ti, len, pos);
    a.play_set = A::PS_ENERGY; Turn(a, 20); Run(a, 3000);
    uint32_t g1; a.engine.PatternOf(0, g1, ac, ti, len, pos);
    CHECK(__builtin_popcount(g1) > __builtin_popcount(g0), "Energy: more hits (%d -> %d)", __builtin_popcount(g0), __builtin_popcount(g1));
    a.play_set = A::PS_SPACE; Turn(a, 20); OC::IOFrame f; int hi = 0;
    Run(a, 2000);                                                        // the gate already open finishes
    for (int k = 0; k < 40000; ++k) { a.Process(&f); hi += a.outputs_[0] > 1536; }
    CHECK(hi == 0, "Space 100 %%: lane 1 silent (%d ticks high)", hi); }

  // ---- 10. not saved; every setting and selection draws with the firmware font
  { static A a; Setup(a); ToLane(a, 0); a.play_set = A::PS_ENERGY; Turn(a, 10);
    uint8_t b[1024]; memset(b, 0, sizeof b); util::StreamBufferWriter w(b, sizeof b); const size_t n = a.SaveAppData(w);
    static A r; r.Init(); util::StreamBufferReader rd(b, n); r.RestoreAppData(rd);
    CHECK(n == 953 && r.engine.lane[0].prob == a.engine.lane[0].prob && r.MacroAmount(0, 0) == 50, "v8.3 (format 10): the sound and the amount are saved (%d)", r.MacroAmount(0, 0));
    a.play_grp_mask[0] = 0x0C; a.play_grp_mask[1] = 0x30; int bad = 0; bool clash = false;
    for (int ps = 0; ps < A::PS_COUNT; ++ps) for (int sel = 0; sel < 11; ++sel) {
      a.play_set = (int8_t)ps; a.play_all = sel == 8; a.play_grp = (int8_t)(sel > 8 ? sel - 8 : 0); if (sel < 8) a.lane_sel = (int8_t)sel;
      for (int m = 0; m < 2; ++m) { a.play_adj = m; Draw(a); bad += screen().bad_chars;
        int n2 = 0; for (const char *c = A::PlayName(ps); *c; ++c) ++n2;
        clash |= Lit(n2 * 6 + 1, 54, n2 * 6 + 3, 62) != 0 && !m; } }
    CHECK(bad == 0, "%d characters the font cannot draw", bad);
    CHECK(!clash, "the name and the value never touch");
    a.page = A::PAGE_GLOBAL; Draw(a); CHECK(Has("v" JF_APP_VERSION), "GLOBAL shows the version"); }

  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails != 0;
}
