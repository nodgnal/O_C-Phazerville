// v7.6: Density is 0..7 everywhere (lane page, PLAY, CV). Same sound as the old -7..+7, which is
// read from old saves as its distance from 0; saves still write the old byte (7 + density), so
// format 8 and 397 bytes stay and an older build reads a v7.6 save the same.
// g++ -std=c++17 -Istub -I.. v76_test.cc -o v76_test && ./v76_test
#include "HSApplication.h"
#define private public
#include "JansFreakout.h"
#undef private
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
typedef AppJansFreakout A;
static void Enc(A &a, bool left, int v) { UI::Event e{UI::EVENT_ENCODER, (uint16_t)(left ? OC::CONTROL_ENCODER_L : OC::CONTROL_ENCODER_R), v}; a.HandleEncoderEvent(e); }
static void Btn(A &a, int c) { UI::Event d{UI::EVENT_BUTTON_DOWN, (uint16_t)c, 0}, e{UI::EVENT_BUTTON_PRESS, (uint16_t)c, 0}; a.HandleButtonEvent(d); a.HandleButtonEvent(e); }
static bool Has(const char *t) { for (auto &r : screen().text) if (r.find(t) != std::string::npos) return true; return false; }
static void Cursor(A &a, int p) { int8_t l[A::P_COUNT]; int n = a.BuildList(a.lane_sel, l); for (int k = 0; k < n; ++k) if (l[k] == p) a.cursor = (int8_t)k; }
// one 32-step pass of lane 1 (3PO): which steps play
static uint32_t Pass(jf::Engine &e) {
  e.ResetPosition(); uint32_t bits = 0, last = 0xFFFFFFFFu;
  for (int t = 0; t < 2100 * 33; ++t) { e.Tick(); if (e.st[0].cycle != last && e.st[0].cycle < 32) { last = e.st[0].cycle; if (e.st[0].active) bits |= 1u << e.st[0].step_pos; } }
  return bits;
}
int main() {
  // ---- defaults and kits
  { static A a; a.Init(); CHECK(a.engine.lane[0].density == 0 || a.engine.lane[0].src != jf::SRC_3PO, "DRUMS");
    a.engine.LoadKit(1); CHECK(a.engine.lane[0].density == 3, "ACID lane 1 = 3 (was +3)");
    CHECK(!strcmp(jf::kModInfo[jf::JM_DENSITY].name, "DN") && jf::kModInfo[jf::JM_DENSITY].lo == 0 && jf::kModInfo[jf::JM_DENSITY].hi == 7, "CV range 0..7"); }
  // ---- the lane page: 0..7, right = busier, no sign on screen
  { static A a; a.Init(); a.engine.LoadKit(1); a.page = A::PAGE_LANE; a.lane_page = A::LP_PATTERN; a.lane_sel = 0; Cursor(a, A::P_DENS);
    screen().clear(); screen().bad_chars = 0; a.DrawMenu(); CHECK(Has("Density") && !Has("+3") && screen().bad_chars == 0, "row reads 'Density 3'");
    Btn(a, OC::CONTROL_BUTTON_R); for (int i = 0; i < 10; ++i) Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(a.engine.lane[0].density == 7, "up stops at 7 (%d)", a.engine.lane[0].density);
    Btn(a, OC::CONTROL_BUTTON_R); for (int i = 0; i < 10; ++i) Enc(a, false, -1); Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(a.engine.lane[0].density == 0, "down stops at 0 (%d)", a.engine.lane[0].density);
    // PATTERN page and PLAY show the same number
    a.engine.lane[0].density = 5; screen().clear(); a.DrawMenu(); const bool lane5 = Has("5");
    a.page = A::PAGE_PLAY; a.play_set = A::PS_DENS; screen().clear(); a.DrawMenu();
    CHECK(lane5 && screen().text[6].find("5") != std::string::npos, "both pages read 5: '%s'", screen().text[6].c_str()); }
  // ---- same sound as before: old +n and -n both equal new n (hit rates and hits only added)
  { static jf::Engine e; long hits[8] = {0}; int subset = 0, full = 0;
    for (int seed = 1; seed <= 40; ++seed) {
      e.Init(); e.LoadKit(1); e.lane[0].steps = 32; e.lane[0].tie = 0; e.lane[0].accent = 0; e.lane[0].prob = 100; e.lane[1].follow = 0; e.lane[0].seed = (uint16_t)seed;
      uint32_t prev = 0;
      for (int d = 0; d <= 7; ++d) { e.lane[0].density = (uint8_t)d; const uint32_t b = Pass(e); hits[d] += __builtin_popcount(b); if (prev & ~b) ++subset; prev = b; if (d == 7) full += b == 0xFFFFFFFFu; } }
    const double r0 = hits[0] / (40.0 * 32), r3 = hits[3] / (40.0 * 32);
    printf("hit rate by density: 0:%.2f 3:%.2f 7:%.2f\n", r0, r3, hits[7] / (40.0 * 32));
    CHECK(subset == 0 && full == 40, "busier only adds hits; 7 = every step");
    CHECK(r0 > 0.04 && r0 < 0.18 && r3 > 0.40 && r3 < 0.64, "TB-3PO rates 10 %% and 52 %%"); }
  // ---- CV rises smoothly: from knob 3, a rising CV never makes it sparser
  { static jf::Engine e; e.Init(); e.LoadKit(1); e.lane[0].density = 3;
    e.mod[0].target = 1; e.mod[0].param = jf::JM_DENSITY; e.mod[0].atten = 20; e.mod[0].offset = 0;
    int prev = -1; bool mono = true, top = false, bottom = false;
    for (int mv = -6000; mv <= 6000; mv += 250) { e.cv_in[0] = mv * 1536 / 1000; for (int t = 0; t < 400; ++t) e.Tick();
      const int d = e.eff[0].density; mono &= d >= prev; prev = d; top |= d == 7; bottom |= d == 0; }
    CHECK(mono && top && bottom, "-6 V to +6 V: 0 up to 7 with no dip (mono %d)", mono); }
  // ---- saves: old -n and +n load as n; v7.6 writes the old byte; 953 bytes
  { static A a; a.Init(); a.engine.LoadKit(1); a.engine.lane[0].density = 3; a.engine.lane[4].density = 7; a.engine.lane[5].density = 0;
    uint8_t b[1024]; memset(b, 0, sizeof b); util::StreamBufferWriter w(b, sizeof b); const size_t n = a.SaveAppData(w);
    const size_t dn0 = 5 + 17;                            // lane 1: header 5, then 17 bytes to density
    CHECK(n == 953 && b[dn0] == 10 && b[dn0 + 4 * 45] == 14 && b[dn0 + 5 * 45] == 7, "writes 7 + density (%d %d %d)", b[dn0], b[dn0 + 180], b[dn0 + 225]);
    static A r; r.Init(); { util::StreamBufferReader rd(b, n); r.RestoreAppData(rd); }
    CHECK(r.engine.lane[0].density == 3 && r.engine.lane[4].density == 7 && r.engine.lane[5].density == 0, "round trip");
    b[dn0] = 4; b[dn0 + 45] = 10; b[dn0 + 2 * 45] = 0; b[dn0 + 3 * 45] = 200;   // old -3, +3, -7, garbage
    { util::StreamBufferReader rd(b, n); r.RestoreAppData(rd); }
    CHECK(r.engine.lane[0].density == 3 && r.engine.lane[1].density == 3 && r.engine.lane[2].density == 7 && r.engine.lane[3].density == 0,
      "old -3 / +3 / -7 / garbage -> 3 3 7 0 (%d %d %d %d)", r.engine.lane[0].density, r.engine.lane[1].density, r.engine.lane[2].density, r.engine.lane[3].density); }
  // ---- version
  { static A a; a.Init(); a.page = A::PAGE_GLOBAL; screen().clear(); a.DrawMenu(); CHECK(Has("v" JF_APP_VERSION), "GLOBAL shows the version"); }
  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails != 0;
}
