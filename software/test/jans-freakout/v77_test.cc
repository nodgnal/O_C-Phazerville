// v7.7: the PATTERN page's Seed row rolls like PLAY (right = new random seed, left = back, shared
// 8-seed history, lands on the bar's 1), hold right on Seed types a seed digit by digit, and the
// PATTERN page is grouped by job: the pattern, the feel, keep it, timing, follow.
// g++ -std=c++17 -Istub -I.. v77_test.cc -o v77_test && ./v77_test
#include "HSApplication.h"
#define private public
#include "JansFreakout.h"
#undef private
#include <vector>
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
typedef AppJansFreakout A;
static void Enc(A &a, bool left, int v) { UI::Event e{UI::EVENT_ENCODER, (uint16_t)(left ? OC::CONTROL_ENCODER_L : OC::CONTROL_ENCODER_R), v}; a.HandleEncoderEvent(e); }
static void Ev(A &a, UI::EventType t, int c) { UI::Event e{t, (uint16_t)c, 0}; a.HandleButtonEvent(e); }
static void Btn(A &a, int c) { Ev(a, UI::EVENT_BUTTON_DOWN, c); Ev(a, UI::EVENT_BUTTON_PRESS, c); }
static void HoldR(A &a) { Ev(a, UI::EVENT_BUTTON_DOWN, OC::CONTROL_BUTTON_R); Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_R); Ev(a, UI::EVENT_BUTTON_LONG_RELEASE, OC::CONTROL_BUTTON_R); }
static void Run(A &a, long t) { OC::IOFrame f; for (long i = 0; i < t; ++i) a.Process(&f); }
static void ToBar(A &a) { OC::IOFrame f; uint32_t b = a.engine.beat; do { a.Process(&f); } while (a.engine.beat == b || (a.engine.beat & 3)); }
static void Draw(A &a) { screen().clear(); screen().bad_chars = 0; a.DrawMenu(); }
static bool Has(const char *t) { for (auto &r : screen().text) if (r.find(t) != std::string::npos) return true; return false; }
static int Lit(int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) n += screen().px[y][x] == '#'; return n; }
static void Cursor(A &a, int p) { int8_t l[A::P_COUNT]; int n = a.BuildList(a.lane_sel, l); for (int k = 0; k < n; ++k) if (l[k] == p) a.cursor = (int8_t)k; }
static std::vector<int> Rows(A &a, int l) { int8_t o[A::P_COUNT]; const int n = a.BuildList(l, o, A::LP_PATTERN); return std::vector<int>(o, o + n); }
// the text row (0..7) a row of the list is drawn on, and its y
static int RowY(A &a) { int8_t l[A::P_COUNT]; const int n = a.BuildList(a.lane_sel, l); const int top = constrain((int)a.cursor - 1, 0, n > 4 ? n - 4 : 0); return 31 + (a.cursor - top) * 8; }
static void PatternSeed(A &a, int lane) { a.page = A::PAGE_LANE; a.lane_page = A::LP_PATTERN; a.lane_sel = (int8_t)lane; Cursor(a, A::P_SEED); }

int main() {
  // ---- 1. the PATTERN page order, every kind of lane
  { static A a; a.Init(); a.engine.LoadKit(1);                         // ACID: 1 GATE 3PO, 2 PITCH follows 1, 3-4 TRIG Euclid, 5-8 CV
    // v7.8 orders
    const std::vector<int> g3po = { A::P_SRC, A::P_SEED, A::P_DENS, A::P_STEPS, A::P_ROT, A::P_LOOP, A::P_ACC, A::P_TIE, A::P_PHASE, A::P_NUDGE, A::P_HUMAN,
                                    A::P_DRIFT, A::P_PROB, A::P_COPY, A::P_BANK, A::P_LOCK, A::P_FOLLOW };
    CHECK(Rows(a, 0) == g3po, "3PO GATE lane order (v8.3: Nudge, Humanize after Phase)");
    const std::vector<int> teu = { A::P_SRC, A::P_SEED, A::P_EUCLID, A::P_STEPS, A::P_PULSES, A::P_ROT, A::P_LOOP, A::P_ACC, A::P_TIE,
                                   A::P_PHASE, A::P_NUDGE, A::P_HUMAN, A::P_PROB, A::P_COPY, A::P_BANK, A::P_LOCK, A::P_FOLLOW };
    CHECK(Rows(a, 2) == teu, "Euclid TRIG lane order");
    const std::vector<int> cv = { A::P_SRC, A::P_SEED, A::P_EUCLID, A::P_STEPS, A::P_PULSES, A::P_ROT, A::P_LOOP, A::P_PHASE,
                                  A::P_PROB, A::P_COPY, A::P_BANK, A::P_LOCK, A::P_FOLLOW };
    CHECK(Rows(a, 4) == cv, "CV lane: no Accent, no Tie");
    CHECK(Rows(a, 1) == std::vector<int>{ A::P_FOLLOW }, "follower: Follow only");
    a.engine.lane[1].follow = 0;                                          // a pitch lane with its own pattern: Tie, no Accent
    const std::vector<int> pe = { A::P_SRC, A::P_SEED, A::P_EUCLID, A::P_STEPS, A::P_PULSES, A::P_ROT, A::P_LOOP, A::P_TIE,
                                  A::P_PHASE, A::P_NUDGE, A::P_HUMAN, A::P_PROB, A::P_COPY, A::P_BANK, A::P_LOCK, A::P_FOLLOW };
    CHECK(Rows(a, 1) == pe, "own pitch lane order");
    a.engine.lane[0].src = jf::SRC_EUCLID; std::vector<int> r = Rows(a, 0); bool dr = false; for (int p : r) dr |= p == A::P_DRIFT;
    CHECK(!dr, "no Drift on a Euclid lane");
    // every row of every lane still fits and draws with the firmware font (Seed is now near the top)
    a.engine.LoadKit(1); int bad = 0;
    for (int l = 0; l < 8; ++l) { a.lane_sel = (int8_t)l; a.page = A::PAGE_LANE; a.lane_page = A::LP_PATTERN;
      const int n = (int)Rows(a, l).size(); for (int c = 0; c < n; ++c) { a.cursor = (int8_t)c; Draw(a); bad += screen().bad_chars; } }
    CHECK(bad == 0, "%d characters the font cannot draw", bad);
    // the cursor stays on the same setting when a lane change or a Source change rebuilds the list
    a.lane_sel = 2; Cursor(a, A::P_BANK); a.lane_page = A::LP_PATTERN; Enc(a, true, 1);
    CHECK(a.lane_sel == 3 && a.CurrentParam() == A::P_BANK, "lane change keeps the cursor on Bank"); }

  // ---- 2. the Seed row rolls like PLAY: waits for the bar, left goes back, shared history
  { static A a; a.Init(); a.engine.LoadKit(1); a.engine.ResetPosition(); a.engine.running = true;
    Run(a, 20000); while ((a.engine.beat & 3) == 0) Run(a, 500);
    PatternSeed(a, 0); const uint16_t s0 = a.engine.lane[0].seed;
    Btn(a, OC::CONTROL_BUTTON_R); CHECK(a.isEditing, "right press edits Seed");
    Enc(a, false, 1);
    const uint16_t s1 = a.engine.TargetSeed(0);
    CHECK(a.engine.SeedPending(0) && a.engine.lane[0].seed == s0 && s1 != s0, "right turn: a new seed waits (%d>%d)", s0, s1);
    Draw(a); { char want[24]; snprintf(want, sizeof want, "%d>%d", s0, s1); CHECK(Has(want), "row shows '%s'", want); }
    Enc(a, false, 10);                                                     // a fast or held turn: still one roll
    const uint16_t s2 = a.engine.TargetSeed(0);
    CHECK(s2 != s1 && a.engine.SeedHistory(0) == 2, "a x10 turn is one roll (history %d)", a.engine.SeedHistory(0));
    Enc(a, false, -1); CHECK(a.engine.TargetSeed(0) == s1, "left: back to the one before");
    Enc(a, false, -1); CHECK(a.engine.TargetSeed(0) == s0 && !a.engine.SeedPending(0), "left again: the seed it had, nothing waits");
    Enc(a, false, 1); const uint16_t s3 = a.engine.TargetSeed(0);
    // lands exactly on the bar's 1, not before
    { OC::IOFrame f; uint32_t b = a.engine.beat; bool early = false;
      while (true) { a.Process(&f); if (a.engine.beat != b) { b = a.engine.beat; if ((b & 3) == 0) break; } early |= a.engine.lane[0].seed != s0; }
      CHECK(!early && a.engine.lane[0].seed == s3 && !a.engine.SeedPending(0), "lands on the bar's 1"); }
    Btn(a, OC::CONTROL_BUTTON_R); CHECK(!a.isEditing, "right press finishes");
    // shared with PLAY: roll on PLAY, step back on PATTERN
    a.page = A::PAGE_PLAY; a.play_set = A::PS_SEED; a.lane_sel = 0; a.play_adj = true; Enc(a, false, 1); const uint16_t p1 = a.engine.TargetSeed(0);
    PatternSeed(a, 0); Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, -1);
    CHECK(p1 != s3 && a.engine.TargetSeed(0) == s3, "PATTERN left undoes a PLAY roll");
    Btn(a, OC::CONTROL_BUTTON_R);
    // a Euclid lane rolls the same way; stopped = at once
    a.engine.running = false; Run(a, 5); PatternSeed(a, 2); const uint16_t e0 = a.engine.lane[2].seed;
    Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R); Run(a, 2);
    CHECK(a.engine.lane[2].seed != e0 && !a.engine.SeedPending(2), "stopped: a Euclid lane's roll lands at once");
    // a bank change cancels a waiting roll (as on PLAY)
    a.engine.running = true; Run(a, 3000); PatternSeed(a, 3); Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(a.engine.SeedPending(3), "waiting"); a.engine.SelectBank(3, 1); CHECK(!a.engine.SeedPending(3), "bank change cancels it"); }

  // ---- 3. a locked lane: no roll, no typing
  { static A a; a.Init(); a.engine.LoadKit(1); a.engine.running = true; Run(a, 3000);
    a.engine.lane[0].lock = 1; PatternSeed(a, 0); const uint16_t s = a.engine.lane[0].seed;
    Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, 1); Enc(a, false, -1); Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(!a.engine.SeedPending(0) && a.engine.lane[0].seed == s, "locked: turning Seed does nothing");
    HoldR(a); CHECK(!a.SeedEntry(), "locked: hold right does not open typing");
    CHECK(!a.engine.SetSeed(0, 1234) && !a.engine.SeedPending(0), "engine refuses a typed seed on a locked lane"); }

  // ---- 4. typing a seed: hold right on Seed
  { static A a; a.Init(); a.engine.LoadKit(1); a.engine.ResetPosition(); a.engine.running = true;
    Run(a, 20000); while ((a.engine.beat & 3) == 0) Run(a, 500);
    PatternSeed(a, 0); a.engine.lane[0].seed = 4021; a.engine.CancelSeed(0);
    HoldR(a);                                                             // LONG_PRESS opens it; the LONG_RELEASE after does nothing
    CHECK(a.SeedEntry() && a.seed_digit == 0 && a.seed_num == 4021 && !a.isEditing, "hold right: typing starts on the first digit with the seed");
    const int y = RowY(a);
    Draw(a); CHECK(Has("04021") && screen().bad_chars == 0, "row shows all 5 digits: '04021'");
    CHECK(Lit(93, y - 1, 99, y + 7) > 30 && Lit(0, y - 1, 60, y + 7) < 150, "only the first digit is inverted (%d, name %d)", Lit(93, y - 1, 99, y + 7), Lit(0, y - 1, 60, y + 7));
    Enc(a, false, 1); CHECK(a.seed_num == 14021, "right: first digit 0 -> 1");
    Enc(a, false, -1); Enc(a, false, -1); CHECK(a.seed_num == 65535, "1 -> 0 -> 9 wraps; 94021 is held at the top, 65535 (%d)", a.seed_num);
    Enc(a, false, -1); CHECK(a.seed_num == 55535, "9 (shown 6) down -> 5: 55535 (%d)", a.seed_num);
    a.seed_num = 4021; Enc(a, true, 1); CHECK(a.seed_digit == 1, "left turn: next digit");
    const uint8_t lane_before = (uint8_t)a.lane_sel; for (int i = 0; i < 6; ++i) Enc(a, true, 1);
    CHECK(a.seed_digit == 4 && a.lane_sel == lane_before, "digit stops at 4, the lane does not change");
    Enc(a, false, 10); CHECK(a.seed_num == 4022, "a x10 turn moves a digit by 1 (%d)", a.seed_num);
    Enc(a, false, -1); Enc(a, false, -1); Enc(a, false, -1); CHECK(a.seed_num == 4029, "1 -> 0 -> 9: last digit wraps (%d)", a.seed_num);
    Enc(a, true, -1); Enc(a, false, 1); CHECK(a.seed_num == 4039, "tens digit (%d)", a.seed_num);
    Draw(a); CHECK(Has("04039") && Lit(111, y - 1, 117, y + 7) > 30 && Lit(119, y - 1, 124, y + 7) < 25 && Lit(93, y - 1, 99, y + 7) < 25, "row shows 04039, only the tens digit inverted (%d %d %d)", Lit(111, y - 1, 117, y + 7), Lit(119, y - 1, 124, y + 7), Lit(93, y - 1, 99, y + 7));
    Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_R); CHECK(a.SeedEntry() && a.seed_num == 4039, "a second hold changes nothing");
    Ev(a, UI::EVENT_BUTTON_LONG_RELEASE, OC::CONTROL_BUTTON_R); CHECK(a.SeedEntry(), "a long release does not set it");
    Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(!a.SeedEntry() && !a.isEditing && a.engine.SeedPending(0) && a.engine.TargetSeed(0) == 4039 && a.engine.lane[0].seed == 4021, "right press: 4039 waits for the bar");
    Draw(a); CHECK(Has("4021>4039"), "row shows 4021>4039");
    ToBar(a); CHECK(a.engine.lane[0].seed == 4039, "typed seed lands on the bar's 1");
    Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, -1); Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(a.engine.TargetSeed(0) == 4021, "left turn undoes the typed seed (shared history)");
    ToBar(a);
    // typing the seed it already has: nothing waits, no history entry
    const int h = a.engine.SeedHistory(0); HoldR(a); Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(!a.engine.SeedPending(0) && a.engine.SeedHistory(0) == h, "same number: no change");
    // typing starts from a waiting seed, so you edit what you will hear
    Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R); const uint16_t w = a.engine.TargetSeed(0);
    HoldR(a); CHECK(a.seed_num == w, "typing starts from the waiting seed"); Btn(a, OC::CONTROL_BUTTON_Y); }

  // ---- 5. cancel: B, Y, A, a menu; hold right elsewhere does nothing
  { static A a; a.Init(); a.engine.LoadKit(1);
    const uint16_t s = a.engine.lane[0].seed;
    PatternSeed(a, 0); HoldR(a); Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_B);
    CHECK(!a.SeedEntry() && a.page == A::PAGE_LANE && a.lane_page == A::LP_MOD && !a.engine.SeedPending(0) && a.engine.lane[0].seed == s, "B cancels (v8.0: and goes on to MOD)");
    PatternSeed(a, 0); HoldR(a); Btn(a, OC::CONTROL_BUTTON_Y); CHECK(!a.SeedEntry() && a.page == A::PAGE_LANE && a.lane_page == A::LP_PATTERN && !a.engine.SeedPending(0), "Y cancels (v7.9: and stays on the page)");
    PatternSeed(a, 0); HoldR(a); Ev(a, UI::EVENT_BUTTON_DOWN, OC::CONTROL_BUTTON_A); Ev(a, UI::EVENT_BUTTON_PRESS, OC::CONTROL_BUTTON_A);
    CHECK(!a.SeedEntry() && a.page == A::PAGE_LANE && a.lane_page == A::LP_SOUND && !a.engine.SeedPending(0), "A cancels (v8.0: and goes back to SOUND)");
    PatternSeed(a, 0); HoldR(a); a.HandleAppEvent(OC::APP_EVENT_SUSPEND); CHECK(!a.SeedEntry(), "a menu cancels");
    // hold right anywhere else: nothing
    PatternSeed(a, 0); Cursor(a, A::P_BANK); HoldR(a); CHECK(!a.SeedEntry() && !a.isEditing, "hold right on Bank: nothing");
    a.lane_page = A::LP_SOUND; a.cursor = 0; HoldR(a); CHECK(!a.SeedEntry(), "hold right on SOUND: nothing");
    a.page = A::PAGE_PLAY; a.play_set = A::PS_SEED; HoldR(a); CHECK(!a.SeedEntry() && !a.engine.SeedPending(0), "hold right on PLAY: nothing");
    a.page = A::PAGE_GLOBAL; HoldR(a); CHECK(!a.SeedEntry(), "hold right on GLOBAL: nothing");
    // X, Z and hold left still work while typing; typing stays open
    PatternSeed(a, 0); HoldR(a); Ev(a, UI::EVENT_BUTTON_DOWN, OC::CONTROL_BUTTON_X); Ev(a, UI::EVENT_BUTTON_PRESS, OC::CONTROL_BUTTON_X);
    Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_L);
    CHECK(a.SeedEntry() && a.engine.x_drop == 1 && a.engine.lane[0].mute == 1, "X and hold left work, typing stays open");
    Btn(a, OC::CONTROL_BUTTON_B); }

  // ---- 6. save unchanged; a typed seed is saved once it has landed; version
  { static A a; a.Init(); a.engine.running = false; PatternSeed(a, 4); HoldR(a);
    a.seed_num = 31337; Btn(a, OC::CONTROL_BUTTON_R); Run(a, 3);
    CHECK(a.engine.lane[4].seed == 31337, "stopped: typed seed lands at once");
    uint8_t b[1024]; memset(b, 0, sizeof b); util::StreamBufferWriter w(b, sizeof b); const size_t n = a.SaveAppData(w);
    static A r; r.Init(); util::StreamBufferReader rd(b, n); r.RestoreAppData(rd);
    CHECK(n == 953 && r.engine.lane[4].seed == 31337, "953 bytes, typed seed saved");
    // a seed still waiting for the bar is not saved (the manual says so)
    a.engine.running = true; Run(a, 3000); while ((a.engine.beat & 3) == 0) Run(a, 500);
    PatternSeed(a, 4); HoldR(a); a.seed_num = 12345; Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(a.engine.SeedPending(4), "12345 waits");
    { uint8_t b2[1024]; memset(b2, 0, sizeof b2); util::StreamBufferWriter w2(b2, sizeof b2); const size_t n2 = a.SaveAppData(w2);
      static A r2; r2.Init(); util::StreamBufferReader rd2(b2, n2); r2.RestoreAppData(rd2);
      CHECK(r2.engine.lane[4].seed == 31337, "a waiting seed is not saved (%d)", r2.engine.lane[4].seed); }
    a.page = A::PAGE_GLOBAL; Draw(a); CHECK(Has("v" JF_APP_VERSION), "GLOBAL shows the version"); }

  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails != 0;
}
