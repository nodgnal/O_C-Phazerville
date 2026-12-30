// v7.8: SOUND page with Ratio first, new PATTERN order, PLAY list with Loop (Steps off PLAY),
// the PLAY name inverse only once selected, hold Y = FREAKOUT on PLAY only, SCOPE option B.
// g++ -std=c++17 -Istub -I.. v78_test.cc -o v78_test && ./v78_test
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
static void Run(A &a, long t) { OC::IOFrame f; for (long i = 0; i < t; ++i) a.Process(&f); }
static bool Has(const char *t) { for (auto &r : screen().text) if (r.find(t) != std::string::npos) return true; return false; }
static int Lit(int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) n += screen().px[y][x] == '#'; return n; }
static void Draw(A &a) { screen().clear(); screen().bad_chars = 0; a.DrawMenu(); }

static std::vector<int> Rows(A &a, int l, int lp) { int8_t o[A::P_COUNT]; const int n = a.BuildList(l, o, lp); return std::vector<int>(o, o + n); }
static int Pending(A &a) { int p = 0; for (int i = 0; i < 8; ++i) p += a.engine.SeedPending(i); return p; }
static void HoldY(A &a) { Ev(a, UI::EVENT_BUTTON_DOWN, OC::CONTROL_BUTTON_Y); Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_Y); Ev(a, UI::EVENT_BUTTON_LONG_RELEASE, OC::CONTROL_BUTTON_Y); }

int main() {
  // ---- 1. SOUND page orders (Ratio first; a follower has none)
  { static A a; a.Init(); a.engine.LoadKit(1);                         // ACID: 1 GATE 3PO, 2 PITCH follows 1, 3-4 TRIG Euclid, 5-8 CV
    const std::vector<int> gate = { A::P_RATIO, A::P_TYPE, A::P_WIDTH, A::P_LEVEL, A::P_XDROP, A::P_MUTE };
    CHECK(Rows(a, 0, A::LP_SOUND) == gate, "GATE: Ratio, Type, Width, Level, X drop, Mute");
    CHECK(Rows(a, 2, A::LP_SOUND) == gate, "TRIG: Ratio, Type, Trig length, Level, X drop, Mute");
    a.lane_sel = 2; a.page = A::PAGE_LANE; a.lane_page = A::LP_SOUND; a.cursor = 2; Draw(a);
    CHECK(Has("Trig length"), "TRIG row 3 reads Trig length");
    a.lane_sel = 0; Draw(a); CHECK(Has("Width"), "GATE row 3 reads Width");
    const std::vector<int> cv = { A::P_RATIO, A::P_TYPE, A::P_SHAPE, A::P_LEVEL, A::P_OFFSET, A::P_WIDTH, A::P_ATT, A::P_DEC, A::P_SKEW, A::P_RESTART, A::P_RISER, A::P_XDROP, A::P_MUTE };
    CHECK(Rows(a, 4, A::LP_SOUND) == cv, "CV order");
    const std::vector<int> pitch = { A::P_RATIO, A::P_TYPE, A::P_SHAPE, A::P_SCALE, A::P_ROOT, A::P_RANGE, A::P_OCT, A::P_OFFSET, A::P_BIAS,
                                     A::P_SLEW, A::P_REPEAT, A::P_OCTJ, A::P_TRANS, A::P_XDROP, A::P_MUTE };
    std::vector<int> fp(pitch.begin() + 1, pitch.end());
    CHECK(Rows(a, 1, A::LP_SOUND) == fp, "following PITCH lane: same order, no Ratio");
    a.engine.lane[1].follow = 0;
    CHECK(Rows(a, 1, A::LP_SOUND) == pitch, "own PITCH order");
    // names in that order on screen
    a.lane_sel = 1; a.lane_page = A::LP_SOUND;
    static const char *nm[] = { "Ratio", "Type", "Shape", "Scale", "Root", "Range", "Octave", "Offset", "Bias", "Slide", "Repeat", "Octave jump", "Transpose", "X drop", "Mute" };
    for (int c = 0; c < 15; ++c) { a.cursor = (int8_t)c; Draw(a); CHECK(Has(nm[c]) && screen().bad_chars == 0, "PITCH row %d '%s' on screen", c, nm[c]); }
    // every lane, both pages: each setting once, every row draws with the firmware font
    a.engine.LoadKit(1); int bad = 0;
    for (int k = 0; k < 3; ++k) { a.engine.LoadKit(k);
      for (int l = 0; l < 8; ++l) { int8_t all[A::P_COUNT]; const int n = a.BuildAll(l, all); uint64_t seen = 0; bool twice = false;
        for (int i = 0; i < n; ++i) { twice |= (seen >> all[i]) & 1; seen |= 1ull << all[i]; }
        CHECK(!twice, "kit %d lane %d: a setting on two rows", k, l + 1);
        for (int lp = A::LP_SOUND; lp <= A::LP_PATTERN; ++lp) { a.lane_sel = (int8_t)l; a.lane_page = (int8_t)lp;
          const int m = (int)Rows(a, l, lp).size(); for (int c = 0; c < m; ++c) { a.cursor = (int8_t)c; Draw(a); bad += screen().bad_chars; } } } }
    CHECK(bad == 0, "%d characters the font cannot draw", bad);
    // the cursor stays on its setting across lanes (Ratio row 1 -> follower falls back sensibly)
    a.engine.LoadKit(1); a.page = A::PAGE_LANE; a.lane_page = A::LP_SOUND; a.lane_sel = 0; a.cursor = 0;
    CHECK(a.CurrentParam() == A::P_RATIO, "lane 1 row 1 = Ratio");
    Enc(a, true, 1); CHECK(a.lane_sel == 1 && a.cursor >= 0 && a.cursor < (int)Rows(a, 1, A::LP_SOUND).size(), "to the follower: cursor in range");
    Enc(a, true, 1); CHECK(a.lane_sel == 2, "lane 3"); }

  // ---- 2. PATTERN orders (Ratio gone; Accent TRIG/GATE; Tie TRIG/GATE/pitch)
  { static A a; a.Init(); a.engine.LoadKit(1);
    bool r = false; for (int l = 0; l < 8; ++l) for (int p : Rows(a, l, A::LP_PATTERN)) r |= p == A::P_RATIO;
    CHECK(!r, "no Ratio on any PATTERN page");
    CHECK(Rows(a, 1, A::LP_PATTERN) == std::vector<int>{ A::P_FOLLOW }, "follower: Follow only"); }

  // ---- 3. PLAY list: Seed, Density, Drift, Loop, Probability, Tie, Slide, Repeat, Octave jump, X drop
  { static A a; a.Init(); a.engine.LoadKit(1); a.page = A::PAGE_PLAY;
    static const char *nm[] = { "Seed", "Density", "Drift", "Loop", "Probability", "Tie", "Range", "Slide", "Repeat", "Octave jump", "X drop",
                                "Energy", "Chaos", "Space", "Focus" };   // v7.9 macros; v8.1 Range and Focus
    CHECK(A::PS_COUNT == 15, "15 PLAY settings");
    for (int k = 0; k < A::PS_COUNT; ++k) { CHECK(a.play_set == k && !strcmp(A::PlayName(k), nm[k]), "PLAY %d = %s", k, nm[k]); Enc(a, true, 1); }
    CHECK(a.play_set == A::PS_SEED, "wraps to Seed");
    bool steps = false; for (int k = 0; k < A::PS_COUNT; ++k) steps |= !strcmp(A::PlayName(k), "Steps"); CHECK(!steps, "no Steps on PLAY");
    // Loop acts on the leader of every lane
    a.play_set = A::PS_LOOP; for (int l = 0; l < 8; ++l) CHECK(a.PlayTarget(A::PS_LOOP, l) == a.engine.LeaderOf(l), "Loop target lane %d", l + 1);
    // a Loop set on PLAY plays: lane 1 loops 2 steps
    a.lane_sel = 0; a.play_adj = true; a.engine.lane[0].loop = 0; Enc(a, false, 2);
    CHECK(a.engine.lane[0].loop == 2, "PLAY Loop 2 on lane 1");
    Draw(a); CHECK(Has("Loop") && Has("2") && screen().bad_chars == 0, "Loop 2 on the bottom row");
    // the value lane strip bar for Loop scales to 32
    { int mx = 0; a.PlayValue(A::PS_LOOP, 0, mx); CHECK(mx == 32, "Loop bar full at 32"); }
    // save: same 953 bytes, Loop round trip
    { uint8_t b[1024]; memset(b, 0, sizeof b); util::StreamBufferWriter w(b, sizeof b); const size_t n = a.SaveAppData(w);
      static A r; r.Init(); util::StreamBufferReader rd(b, n); r.RestoreAppData(rd);
      CHECK(n == 953 && r.engine.lane[0].loop == 2, "953 bytes, Loop saved (%zu)", n); } }

  // ---- 4. PLAY highlight: picking = plain name, adjusting = inverse name
  { static A a; a.Init(); a.page = A::PAGE_PLAY;
    for (int k = 0; k < A::PS_COUNT; ++k) { a.play_set = (int8_t)k; int n = (int)strlen(A::PlayName(k));
      a.play_adj = false; Draw(a); const int off = Lit(0, 54, n * 6, 62);
      a.play_adj = true; Draw(a); const int on = Lit(0, 54, n * 6, 62);
      CHECK(on > off + n * 25 && Has(A::PlayName(k)), "%s: inverse only once selected (%d -> %d px)", A::PlayName(k), off, on);
      CHECK(Lit(0, 53, 0, 53) == 0, "nothing above the name row"); }
    a.play_adj = false; a.play_all = false; a.lane_sel = 0; Draw(a); CHECK(Lit(1, 11, 14, 18) > 60, "v8.0: the picked lane is inverted while picking");
    a.play_adj = true; Draw(a); CHECK(Lit(1, 11, 14, 18) > 60, "and while adjusting");
    // the right press switches it both ways (v8.0)
    a.play_adj = false; Btn(a, OC::CONTROL_BUTTON_R); CHECK(a.play_adj, "v8.0: right press = adjust");
    Btn(a, OC::CONTROL_BUTTON_R); CHECK(!a.play_adj, "again: back to picking"); }

  // ---- 5. hold Y: FREAKOUT on PLAY only
  { static A a; a.Init(); a.engine.ResetPosition();
    struct { int page, lp; const char *n; } where[] = { { A::PAGE_LANE, A::LP_SOUND, "SOUND" }, { A::PAGE_LANE, A::LP_PATTERN, "PATTERN" },
      { A::PAGE_LANE, A::LP_MOD, "MOD" }, { A::PAGE_LANE, A::LP_SCOPE, "SCOPE" }, { A::PAGE_CV, 0, "CV" }, { A::PAGE_GLOBAL, 0, "GLOBAL" } };
    for (auto &w : where) { a.page = (int8_t)w.page; a.lane_page = (int8_t)w.lp; if (w.lp == A::LP_SCOPE) a.lane_sel = 4; else a.lane_sel = 0;
      const uint32_t fo = a.engine.freakout_at; HoldY(a);
      CHECK(Pending(a) == 0 && a.engine.freakout_at == fo && a.page == w.page, "hold Y on %s: nothing, same page", w.n); }
    a.page = A::PAGE_GLOBAL; Btn(a, OC::CONTROL_BUTTON_Y); CHECK(a.page == A::PAGE_GLOBAL, "v7.9: a short Y changes no page");
    a.engine.running = true; Run(a, 3000);
    a.page = A::PAGE_PLAY; HoldY(a);
    CHECK(Pending(a) > 0 && a.engine.freakout_at && a.page == A::PAGE_PLAY, "hold Y on PLAY: FREAKOUT (%d waiting)", Pending(a)); }

  // ---- 6. SCOPE page option B
  { static A a; a.Init(); a.page = A::PAGE_LANE; a.lane_page = A::LP_SCOPE; a.lane_sel = 4; a.scope_cursor = 0;   // DRUMS lane 5 CV
    CHECK(A::SF_COUNT == 10 && A::SF_MARK == 9 && A::SF_RATIO == 0 && A::SF_SHAPE == 1 && A::SF_VS == 2 && A::SF_LEVEL == 3 && A::SF_OFFSET == 4
          && A::SF_WIDTH == 5 && A::SF_ATT == 6 && A::SF_DEC == 7 && A::SF_SKEW == 8, "cursor order");
    Draw(a); CHECK(screen().text[0].find("5 RT") == 0, "row 1 starts lane + RT: '%s'", screen().text[0].c_str());
    // each cursor stop inverts its own field, on the right row, and row 2 swaps at Attack
    const int rowy[9] = { 0, 0, 0, 10, 10, 10, 10, 10, 10 };
    for (int c = 0; c < 9; ++c) { a.scope_cursor = (int8_t)c; a.isEditing = false; Draw(a);
      int inv = 0; for (int x = 0; x < 128; ++x) inv += screen().px[rowy[c]][x] == '#';
      CHECK(inv > 0, "field %d: highlight on its row", c);
      CHECK((c >= A::SF_ATT) == Has("AK"), "field %d: row 2 shows %s", c, c >= A::SF_ATT ? "AK DK SK" : "LV OF WD");
      CHECK(screen().bad_chars == 0, "field %d: font ok", c); }
    // every ratio and every value fits without touching its neighbour
    { auto &L = a.engine.lane[4]; int bad = 0;
      for (int r = 0; r < jf::kNumRatios; ++r) { L.ratio = (uint8_t)r; a.scope_cursor = 0; Draw(a); bad += screen().bad_chars;
        const std::string &t = screen().text[0]; CHECK(t.find(jf::kShapeNames[L.shape]) != std::string::npos, "ratio %d: shape still readable '%s'", r, t.c_str()); }
      CHECK(bad == 0, "ratios draw"); }
    // a follower: FL + leader, cursor starts on Shape, Ratio cannot be reached or edited
    { static A b; b.Init(); b.engine.LoadKit(0); b.engine.lane[5].follow = 5; b.page = A::PAGE_LANE; b.lane_page = A::LP_SCOPE;   // lane 6 follows lane 5
      if (b.engine.LeaderOf(5) == 4) {
        b.lane_sel = 5; b.scope_cursor = 0; Draw(b); CHECK(Has("FL5"), "follower shows FL5: '%s'", screen().text[0].c_str());
        const int r0 = b.engine.lane[5].ratio; Btn(b, OC::CONTROL_BUTTON_R); Enc(b, false, 3); Btn(b, OC::CONTROL_BUTTON_R);
        CHECK(b.engine.lane[5].ratio == r0, "follower ratio untouched");
        for (int i = 0; i < 5; ++i) { Enc(b, false, -1); }
        CHECK(b.scope_cursor == A::SF_SHAPE, "follower: cursor stops at Shape (%d)", b.scope_cursor);
        b.lane_sel = 4; b.scope_cursor = A::SF_RATIO; Enc(b, true, 1); CHECK(b.lane_sel == 5 && b.scope_cursor == A::SF_SHAPE, "moving onto a follower: off Ratio");
      } else CHECK(false, "test setup: lane 6 should follow lane 5 (leader %d)", b.engine.LeaderOf(5) + 1); } }

  // ---- 7. version
  { static A a; a.Init(); a.page = A::PAGE_GLOBAL; Draw(a); CHECK(Has("v" JF_APP_VERSION), "GLOBAL shows the version"); }

  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails != 0;
}
