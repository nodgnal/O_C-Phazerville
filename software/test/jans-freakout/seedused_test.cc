// v8.1: the PATTERN page shows the seed as -- when nothing on the lane uses it (a Euclid lane with
// PB 100, no tie, no accent on a TRIG/GATE lane, and no PITCH, RANDOM or SMOOTH lane playing it).
// g++ -std=c++17 -Istub -I.. seedused_test.cc -o seedused_test && ./seedused_test
#include "HSApplication.h"
#define private public
#include "JansFreakout.h"
#undef private
#include <string>
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
typedef AppJansFreakout A;
static const int kV = 1536;
static void Enc(A &a, bool left, int v) { UI::Event e{UI::EVENT_ENCODER, (uint16_t)(left ? OC::CONTROL_ENCODER_L : OC::CONTROL_ENCODER_R), v}; a.HandleEncoderEvent(e); }
static void Btn(A &a, int c) { UI::Event d{UI::EVENT_BUTTON_DOWN, (uint16_t)c, 0}, e{UI::EVENT_BUTTON_PRESS, (uint16_t)c, 0}; a.HandleButtonEvent(d); a.HandleButtonEvent(e); }
static bool Has(const char *t) { for (auto &r : screen().text) if (r.find(t) != std::string::npos) return true; return false; }
static void Draw(A &a) { screen().clear(); screen().bad_chars = 0; a.DrawMenu(); }
static void Settle(A &a) { for (int t = 0; t < 40; ++t) a.engine.Tick(); }
static bool SeedRowShows(A &a, int l, const char *want) {   // the Seed row of lane l on the PATTERN page
  a.page = A::PAGE_LANE; a.lane_page = A::LP_PATTERN; a.lane_sel = (int8_t)l; a.isEditing = false;
  int8_t o[A::P_COUNT]; const int n = a.BuildList(l, o); a.cursor = 0;
  for (int k = 0; k < n; ++k) if (o[k] == A::P_SEED) a.cursor = (int8_t)(k > 0 ? k - 1 : 0);   // cursor just above: row not inverted
  Draw(a);
  for (auto &r : screen().text) if (r.find("Seed") == 0 || r.find(" Seed") != std::string::npos) return r.find(want) != std::string::npos;
  return false;
}

int main() {
  // DRUMS kit: 1-4 TRIG Euclid, 5 SINE, 6 TRIANGLE, 7 SMOOTH random, 8 RANDOM
  { static A a; a.Init(); a.engine.LoadKit(0); Settle(a);
    jf::LaneSettings &K = a.engine.lane[0];
    K.prob = 100; K.accent = 0; K.tie = 0; Settle(a);
    CHECK(!a.SeedUsed(0), "Euclid TRIG, PB 100, AC 0, TI 0: seed unused");
    CHECK(SeedRowShows(a, 0, "--"), "the row shows --");
    K.prob = 90; Settle(a); CHECK(a.SeedUsed(0) && !SeedRowShows(a, 0, "--"), "PB 90: used, number shown");
    K.prob = 100; K.accent = 20; Settle(a); CHECK(a.SeedUsed(0), "TRIG with Accent: used");
    K.accent = 0; K.tie = 10; Settle(a); CHECK(a.SeedUsed(0), "Tie: used");
    K.tie = 0; K.src = jf::SRC_3PO; Settle(a); CHECK(a.SeedUsed(0), "3PO: always used");
    K.src = jf::SRC_EUCLID; Settle(a); CHECK(!a.SeedUsed(0), "back to Euclid: unused");
    // CV lanes
    jf::LaneSettings &S = a.engine.lane[4]; S.prob = 100; S.accent = 30; S.tie = 0; Settle(a);
    CHECK(!a.SeedUsed(4), "SINE with Accent 30: accent does nothing on a CV lane, seed unused");
    CHECK(a.SeedUsed(6) && a.SeedUsed(7), "SMOOTH and RANDOM lanes use the seed");
    S.shape = jf::SHAPE_PITCH; Settle(a); CHECK(a.SeedUsed(4), "PITCH lane uses the seed");
    S.shape = jf::SHAPE_SINE; S.accent = 0;
    // a follower that needs it makes its leader's seed used
    a.engine.lane[7].follow = 5; Settle(a);
    CHECK(a.engine.LeaderOf(7) == 4 && a.SeedUsed(4), "a RANDOM follower: the leader's seed is used");
    a.engine.lane[7].follow = 0; Settle(a); CHECK(!a.SeedUsed(4), "follower gone: unused again");
    // CV moves it: an input on PB makes it count
    a.engine.mod[0].target = 1; a.engine.mod[0].param = jf::JM_PROB; a.engine.mod[0].atten = 20;
    a.engine.cv_in[0] = -2 * kV; for (int t = 0; t < 4000; ++t) a.engine.Tick();
    CHECK(a.engine.eff[0].prob < 100 && a.SeedUsed(0), "CV takes PB under 100: used (live value)");
    a.engine.cv_in[0] = 0; a.engine.mod[0].target = 0; for (int t = 0; t < 4000; ++t) a.engine.Tick();
    CHECK(!a.SeedUsed(0), "CV off: unused");
    // editing, a waiting roll: the number shows so you can see what you do
    a.page = A::PAGE_LANE; a.lane_page = A::LP_PATTERN; a.lane_sel = 0;
    { int8_t o[A::P_COUNT]; const int n = a.BuildList(0, o); for (int k = 0; k < n; ++k) if (o[k] == A::P_SEED) a.cursor = (int8_t)k; }
    Draw(a); CHECK(Has("--"), "cursor on the row, not editing: --");
    Btn(a, OC::CONTROL_BUTTON_R); Draw(a);
    char num[8]; snprintf(num, sizeof num, "%d", (int)a.engine.lane[0].seed);
    CHECK(a.isEditing && Has(num), "editing the row: the seed number shows (%s)", num);
    a.engine.running = true; Enc(a, false, 1); Draw(a);
    CHECK(a.engine.SeedPending(0) && Has(">"), "a roll waits: old>new shows");
    Btn(a, OC::CONTROL_BUTTON_R); Draw(a); CHECK(Has(">") && !Has("--"), "after editing, the waiting roll still shows");
    // the seed is kept and saved even while shown as --
    uint8_t b[1024]; memset(b, 0, sizeof b); util::StreamBufferWriter w(b, sizeof b); const size_t n = a.SaveAppData(w);
    CHECK(n == 953, "save size unchanged (%zu)", n);
    CHECK(screen().bad_chars == 0, "font ok"); }

  if (fails) { printf("FAILED (%d)\n", fails); return 1; }
  printf("ALL PASS\n");
  return 0;
}
