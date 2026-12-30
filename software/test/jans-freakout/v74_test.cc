// v7.4: ALL on the PLAY page keeps the shape (snapshot + group offset), Density shown 0..7,
// Euclid lanes roll ties and accents only on their hits.
// g++ -std=c++17 -Istub -I.. v74_test.cc -o v74_test && ./v74_test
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
static int Busy(A &a, int l) { return a.engine.lane[l].density; }   // v7.6: density is 0..7
// DRUMS kit, lanes 3 and 4 made 3PO with Density -1 and -3 (the user's example), PLAY, Density, ALL
static void Setup(A &a) {
  a.Init();
  for (int l : {2, 3}) { a.engine.lane[l].src = jf::SRC_3PO; a.engine.lane[l].steps = 16; a.engine.lane[l].rot = 0; }
  a.engine.lane[2].density = 1; a.engine.lane[3].density = 3;            // the user's -1 and -3
  a.page = A::PAGE_PLAY; a.play_set = A::PS_DENS; a.play_all = true; a.play_adj = true;
}
int main() {
  // ---- the user's example: the gap of 2 comes back exactly
  { static A a; Setup(a);
    CHECK(a.PlayTarget(A::PS_DENS, 0) < 0 && a.PlayTarget(A::PS_DENS, 2) == 2, "only the 3PO lanes take Density");
    Enc(a, false, -1); CHECK(Busy(a, 2) == 0 && Busy(a, 3) == 2, "down 1: 0 and 2 (%d %d)", Busy(a, 2), Busy(a, 3));
    Enc(a, false, -1); CHECK(Busy(a, 2) == 0 && Busy(a, 3) == 1, "down 2: 0 and 1");
    Enc(a, false, -1); CHECK(Busy(a, 2) == 0 && Busy(a, 3) == 0, "down 3: both at the sparsest");
    Enc(a, false, -1); Enc(a, false, -1); CHECK(a.play_off == -3, "no dead clicks past the end (offset %d)", a.play_off);
    Enc(a, false, 1); Enc(a, false, 1); Enc(a, false, 1);
    CHECK(Busy(a, 2) == 1 && Busy(a, 3) == 3 && a.engine.lane[2].density == 1 && a.engine.lane[3].density == 3, "back up 3: 1 and 3 exactly (%d %d)", a.engine.lane[2].density, a.engine.lane[3].density);
    for (int i = 0; i < 4; ++i) Enc(a, false, 1);
    CHECK(Busy(a, 2) == 5 && Busy(a, 3) == 7, "up 4: 5 and 7, the gap still 2");
    for (int i = 0; i < 5; ++i) Enc(a, false, 1);
    CHECK(Busy(a, 2) == 7 && Busy(a, 3) == 7 && a.play_off == 6, "pinned at the top, offset stops at 6 (%d)", a.play_off);
    for (int i = 0; i < 6; ++i) Enc(a, false, -1);
    CHECK(a.engine.lane[2].density == 1 && a.engine.lane[3].density == 3, "back down 6: the shape is back"); }
  // ---- leaving PLAY commits what you hear
  { static A a; Setup(a); Enc(a, false, -2);                              // 0 and 1
    int n = 0; do { Btn(a, OC::CONTROL_BUTTON_B); ++n; } while (a.page != A::PAGE_PLAY && n < 10);
    CHECK(n == 6 && !a.play_adj, "back on PLAY after B round 6 pages (v8.0, lane 1 has no SCOPE), picking lanes (%d)", n);
    Btn(a, OC::CONTROL_BUTTON_R); CHECK(a.play_adj, "right press: adjusting");
    CHECK(Busy(a, 2) == 0 && Busy(a, 3) == 1, "values stay where they were");
    Enc(a, false, 1); CHECK(Busy(a, 2) == 1 && Busy(a, 3) == 2, "new snapshot: 0,1 -> 1,2 (%d %d)", Busy(a, 2), Busy(a, 3)); }
  // ---- picking another setting forgets; picking a lane and back to ALL does not
  { static A a; Setup(a); Enc(a, false, -2);
    a.play_adj = false; Enc(a, false, -1); Enc(a, false, 1); a.play_adj = true; CHECK(a.play_all, "lane 8 and back to ALL (v8.0: right knob picking)");
    Enc(a, false, 2); CHECK(Busy(a, 2) == 1 && Busy(a, 3) == 3, "lane pick keeps the shape");
    Enc(a, false, -2); Enc(a, true, 1); Enc(a, true, -1); CHECK(a.play_set == A::PS_DENS, "Density again (left turn on and back)");
    Enc(a, false, 2); CHECK(Busy(a, 2) == 2 && Busy(a, 3) == 3, "another setting forgot it: 0,1 -> 2,3"); }
  // ---- an edit anywhere else forgets
  { static A a; Setup(a); Enc(a, false, -2);
    a.engine.lane[3].density = 5;                                          // edited on the lane page
    Enc(a, false, -1); CHECK(Busy(a, 2) == 0 && Busy(a, 3) == 4, "outside edit: fresh snapshot (%d %d)", Busy(a, 2), Busy(a, 3));
    a.play_all = false; a.lane_sel = 3; Enc(a, false, 1); a.play_all = true;   // a single-lane turn
    Enc(a, false, 1); CHECK(Busy(a, 2) == 1 && Busy(a, 3) == 6, "single-lane turn: fresh snapshot"); }
  // ---- Loop on ALL (v7.8): keeps the gaps, OFF = 0 is the bottom end
  { static A a; a.Init(); a.page = A::PAGE_PLAY; a.play_set = A::PS_LOOP; a.play_all = true; a.play_adj = true;
    int l0[8]; for (int i = 0; i < 8; ++i) { a.engine.lane[i].loop = (uint8_t)(i * 2); l0[i] = i * 2; }
    Enc(a, false, 5); bool ok = true; for (int i = 0; i < 8; ++i) ok &= a.engine.lane[i].loop == l0[i] + 5; CHECK(ok, "ALL +5: every lane +5");
    Enc(a, false, -19); CHECK(a.engine.lane[0].loop == 0 && a.engine.lane[7].loop == 0, "pinned at OFF");
    Enc(a, false, 19); ok = true; for (int i = 0; i < 8; ++i) ok &= a.engine.lane[i].loop == l0[i] + 5; CHECK(ok, "turn back: the gaps return");
    Enc(a, false, 40); CHECK(a.engine.lane[0].loop == 32 && a.engine.lane[7].loop == 32, "pinned at 32"); }
  // ---- every number setting keeps its shape, and nothing leaves its range
  { static A a; a.Init(); a.engine.LoadKit(1); a.page = A::PAGE_PLAY; a.play_all = true; a.play_adj = true;
    for (int ps = A::PS_DENS; ps <= A::PS_OCTJ; ++ps) { a.play_set = (int8_t)ps; a.play_snap_ok = false;
      int8_t t[8]; const int n = a.PlayTargets(t); int before[8], mx; for (int k = 0; k < n; ++k) before[k] = a.PlayValue(ps, t[k], mx);
      int lo, hi; A::PlayRange(ps, lo, hi); bool range = true, same = true;
      auto inrange = [&]() { for (int k = 0; k < n; ++k) { const int v = a.PlayValue(ps, t[k], mx); range &= v >= lo && v <= hi; } };
      auto back = [&]() { for (int k = 0; k < n; ++k) same &= a.PlayValue(ps, t[k], mx) == before[k]; };
      for (int i = 0; i < 120; ++i) Enc(a, false, -1);                    // down to the end
      inrange(); const int dn = -a.play_off; for (int i = 0; i < dn; ++i) Enc(a, false, 1); back();
      for (int i = 0; i < 300; ++i) Enc(a, false, 1);                     // up to the end
      inrange(); const int up = a.play_off; for (int i = 0; i < up; ++i) Enc(a, false, -1); back();
      CHECK(range && same && n > 0, "setting %d: in range %d, shape back %d (%d lanes)", ps, range, same, n); } }
  // ---- Density on PLAY reads 0..7; the PATTERN page keeps -7..+7
  { static A a; a.Init(); a.engine.LoadKit(1); a.page = A::PAGE_PLAY; a.play_set = A::PS_DENS; a.lane_sel = 0;
    screen().clear(); a.DrawMenu(); CHECK(Has("Density") && !Has("+3"), "PLAY shows 3, not +3");
    { bool three = false; for (auto &r : screen().text) three |= r.size() && r.find("3") != std::string::npos && r.find("Density") != std::string::npos; CHECK(three, "bottom row 'Density 3'"); }
    a.page = A::PAGE_LANE; a.lane_page = A::LP_PATTERN; a.cursor = 0; screen().clear(); a.DrawMenu();
    CHECK(!Has("+3"), "v7.6: PATTERN page shows 3 too, no sign"); }
  // ---- Euclid: ties and accents only on hits; 3PO unchanged; same rate per played step
  { double eh = 0, et = 0, ea = 0, ph = 0, pt = 0, pa = 0; int stray = 0, rest3po = 0;
    for (int s = 0; s < 300; ++s) {
      static jf::Engine e; e.Init(); e.LoadKit(1); jf::LaneSettings &g = e.lane[0]; g.seed = (uint16_t)(s * 7919 + 3);
      e.ResetPosition(); for (int k = 0; k < 200; ++k) e.Tick();
      auto &c3 = e.pat_[0]; ph += __builtin_popcount(c3.gate); pt += __builtin_popcount(c3.gate & c3.tie); pa += __builtin_popcount(c3.gate & c3.acc);
      rest3po += __builtin_popcount(~c3.gate & 0xFFFF & (c3.tie | c3.acc));
      g.src = jf::SRC_EUCLID; e.ApplyPreset(0, 8); e.ResetPosition(); for (int k = 0; k < 200; ++k) e.Tick();   // BOSSA
      auto &ce = e.pat_[0]; eh += __builtin_popcount(ce.gate); et += __builtin_popcount(ce.gate & ce.tie); ea += __builtin_popcount(ce.gate & ce.acc);
      stray += __builtin_popcount(~ce.gate & (ce.tie | ce.acc)); }
    printf("per played step: Euclid ties %.3f accents %.3f | 3PO ties %.3f accents %.3f\n", et / eh, ea / eh, pt / ph, pa / ph);
    CHECK(stray == 0, "Euclid: %d ties or accents on rests", stray);
    CHECK(rest3po > 0, "3PO still rolls on every step (TB-3PO rule)");
    CHECK(et / eh > 0.13 && et / eh < 0.23 && ea / eh > 0.10 && ea / eh < 0.20, "Euclid rates per played step");
    CHECK(et / eh > 0.7 * pt / ph && et / eh < 1.3 * pt / ph, "tie rate about the same as 3PO"); }
  // ---- save still 953 bytes, nothing new saved
  { static A a; a.Init(); uint8_t b[1024]; util::StreamBufferWriter w(b, sizeof b); CHECK(a.SaveAppData(w) == 953, "953 bytes"); }
  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails != 0;
}
