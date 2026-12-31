// v8.3: feel (GLOBAL Swing, Nudge and Humanize on step lanes, Restart and Riser on CV shapes), Drift
// on CV, CV on the FX sets (TG FX, FX build), the CV page's names (SR JACK / LANE, J / L) and its
// status line in the lane pages' words, LOAD? / LOADED, SAVE on GLOBAL, the ACID kit's 4FLOOR lane 4,
// SONG undo that keeps the bank playing, Y on Morph FX per set (FX build), and save format 10.
// g++ -std=c++17 -Istub -I.. v83_test.cc -o v83_test && ./v83_test
#include "HSApplication.h"
#define private public
#include "JansFreakout.h"
#undef private
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
typedef AppJansFreakout A;
static const int kV = 1536;
static void Enc(A &a, bool left, int v) { UI::Event e{UI::EVENT_ENCODER, (uint16_t)(left ? OC::CONTROL_ENCODER_L : OC::CONTROL_ENCODER_R), v}; a.HandleEncoderEvent(e); }
static void Ev(A &a, UI::EventType t, int c) { UI::Event e{t, (uint16_t)c, 0}; a.HandleButtonEvent(e); }
static void Btn(A &a, int c) { Ev(a, UI::EVENT_BUTTON_DOWN, c); Ev(a, UI::EVENT_BUTTON_PRESS, c); }
static void Hold(A &a, int c) { Ev(a, UI::EVENT_BUTTON_DOWN, c); Ev(a, UI::EVENT_BUTTON_LONG_PRESS, c); Ev(a, UI::EVENT_BUTTON_LONG_RELEASE, c); }
static bool Has(const char *t) { for (auto &r : screen().text) if (r.find(t) != std::string::npos) return true; return false; }
static std::string Row(int r) { std::string s = screen().text[r]; while (!s.empty() && s.back() == ' ') s.pop_back(); return s; }
static void Draw(A &a) { screen().clear(); screen().bad_chars = 0; a.DrawMenu(); }
static void Settle(jf::Engine &e, int ticks = 4000) { for (int t = 0; t < ticks; ++t) e.Tick(); }
static void Run(A &a, int ticks) { OC::IOFrame f; for (int t = 0; t < ticks; ++t) a.Process(&f); }
static void Setup(A &a, int kit = 0) { a.Init(); a.engine.LoadKit(kit); a.ApplyScales(); a.engine.ResetPosition(); a.engine.running = true; }
static void Patch(jf::Engine &e, int in, int target, int param, int atten = 20, int offset = 0) {
  e.mod[in].target = (uint8_t)target; e.mod[in].param = (uint8_t)param; e.mod[in].atten = (int8_t)atten;
  e.mod[in].offset = (int8_t)offset; e.mod[in].src = 0;
}
// the ticks at which lane l's output goes up, over n ticks from a fresh start
static std::vector<int> Onsets(jf::Engine &e, int l, int n) {
  std::vector<int> on; int32_t was = e.out[l];
  for (int t = 0; t < n; ++t) { e.Tick(); if (e.out[l] > was && was <= 0) on.push_back(t); was = e.out[l]; }
  return on;
}
static const double kBeat = 10000000.0 / 1200.0 / 1.0;   // ticks per beat at 120 BPM: 60 / 120 / 60 us = 8333.3

int main() {
  // ---- 1. Swing: the off-beat 16ths move, 8ths and other ratios do not
  { static jf::Engine e; e.Init(); e.running = true;
    e.lane[3].prob = 100;                                    // lane 4: 16ths
    e.SetType(4, jf::TYPE_TRIG); e.SetRatio(4, jf::FindRatio(3, 1)); e.ApplyPreset(4, jf::kEuclidOff);   // lane 5: triplets
    e.swing = 66; e.ResetPosition();
    static jf::Engine f; f = e;
    std::vector<int> s16 = Onsets(e, 3, 17000);
    const double six = kBeat / 4;
    bool ok = s16.size() >= 8;
    for (size_t k = 0; k < s16.size() && k < 8; ++k) {
      const double want = (k / 2) * kBeat / 2 + ((k & 1) ? 0.66 * kBeat / 2 : 0.0);
      ok = ok && fabs(s16[k] - want) <= 1.5;
    }
    CHECK(ok, "swing 66: the second 16th of each 8th starts at 66 %% of it (%d %d %d %d)", s16.size() > 1 ? s16[1] : -1, s16.size() > 2 ? s16[2] : -1, s16.size() > 3 ? s16[3] : -1, (int)six);
    std::vector<int> off = Onsets(f, 1, 34000);
    bool o8 = off.size() >= 4; for (size_t k = 0; k < off.size() && k < 4; ++k) o8 = o8 && fabs(off[k] - (k * kBeat + kBeat / 2)) <= 1.5;
    CHECK(o8, "OFFBEAT 8ths do not move (%d %d %d %d)", off.size() > 0 ? off[0] : -1, off.size() > 1 ? off[1] : -1, off.size() > 2 ? off[2] : -1, off.size() > 3 ? off[3] : -1);
    static jf::Engine g; g.Init(); g.running = true; g.SetType(4, jf::TYPE_TRIG); g.SetRatio(4, jf::FindRatio(3, 1)); g.ApplyPreset(4, jf::kEuclidOff);
    g.swing = 75; g.ResetPosition();
    std::vector<int> tr = Onsets(g, 4, 9000);
    bool t3 = tr.size() >= 3; for (size_t k = 0; k < tr.size() && k < 3; ++k) t3 = t3 && fabs(tr[k] - k * kBeat / 3) <= 1.5;
    CHECK(t3, "a x3 lane has no off-beat 16ths: unchanged (%d)", tr.size() > 1 ? tr[1] : -1);
    static jf::Engine h; h.Init(); h.running = true; h.lane[3].prob = 100; h.swing = 50; h.ResetPosition();
    std::vector<int> st = Onsets(h, 3, 9000);
    bool straight = st.size() >= 4; for (size_t k = 0; k < st.size() && k < 4; ++k) straight = straight && fabs(st[k] - k * kBeat / 4) <= 1.5;
    CHECK(straight, "swing 50 is straight"); }

  // ---- 2. Nudge: late and early, in ms; a late lane still plays step 1
  { for (int nd : { 10, -10, 30 }) {
      static jf::Engine e; e.Init(); e.running = true; e.lane[0].nudge = (int8_t)nd; e.ResetPosition();
      std::vector<int> on = Onsets(e, 0, 26000);
      const double sh = nd * 1000.0 / 60.0;                  // ticks (60 us)
      bool ok = on.size() >= 3;                              // late: sh after each beat; early: step 1 at the start, then sh before
      for (size_t k = 0; k < on.size() && k < 3; ++k) ok = ok && fabs(on[k] - (nd < 0 && k == 0 ? 0.0 : k * kBeat + sh)) <= 2.0;
      CHECK(ok, "nudge %+d ms: steps %.0f ticks off the beat (%d %d %d)", nd, sh, on.size() > 0 ? on[0] : -1, on.size() > 1 ? on[1] : -1, on.size() > 2 ? on[2] : -1);
    }
    // the late lane's first step is step 1 of its pattern (its cycle starts at 0)
    static jf::Engine e; e.Init(); e.running = true; e.lane[0].nudge = 20; e.ResetPosition();
    CHECK(e.st[0].cycle == 0xFFFFFFFFu && !e.st[0].active, "late lane waits before step 1");
    Settle(e, 400); CHECK(e.st[0].cycle == 0 && e.st[0].step_pos == 0, "... then plays step 1 (cycle %u)", e.st[0].cycle);
    // a CV shape ignores Nudge and Humanize (they are not on its page)
    static jf::Engine c; c.Init(); c.running = true; c.lane[4].nudge = 30; c.lane[4].human = 30; c.ResetPosition();
    static jf::Engine c0; c0.Init(); c0.running = true; c0.ResetPosition();
    bool same = true; for (int t = 0; t < 20000; ++t) { c.Tick(); c0.Tick(); same &= c.out[4] == c0.out[4]; }
    CHECK(same, "CV shapes: no nudge, no humanize"); }

  // ---- 3. Humanize: each step up to N ms late, at random; a follower moves with its leader
  { static jf::Engine e; e.Init(); e.LoadKit(1); e.running = true;
    e.lane[0].density = 7; e.lane[0].tie = 0; e.lane[0].human = 20; e.ResetPosition();
    std::vector<int> late; int32_t was = e.out[0]; int pitch_moves = 0, together = 0; int32_t pt = e.st[1].pitch_target;
    for (int t = 0; t < 60000; ++t) {
      e.Tick();
      if (e.out[0] > 0 && was <= 0) {
        const double grid = t / (kBeat / 4); const double frac = (grid - floor(grid + 1e-9)) * kBeat / 4;
        late.push_back((int)lround(frac));
        if (e.st[1].pitch_target != pt) ++together;
      }
      if (e.st[1].pitch_target != pt) { ++pitch_moves; pt = e.st[1].pitch_target; }
      was = e.out[0];
    }
    int lo = 99999, hi = -1; for (int d : late) { lo = std::min(lo, d); hi = std::max(hi, d); }
    CHECK(late.size() > 20 && lo >= 0 && hi <= 334 && hi - lo > 100, "humanize 20 ms: every step 0..333 ticks late, spread (%d..%d of %zu)", lo, hi, late.size());
    CHECK(pitch_moves > 5 && together >= pitch_moves - 1, "the pitch follower changes note exactly when its leader's gate starts (%d of %d)", together, pitch_moves); }

  // ---- 4. Restart: a CV shape starts its cycle again on a beat
  { static jf::Engine e; e.Init(); e.running = true; e.lane[4].restart = 100; e.ResetPosition();   // one sine per bar
    int at_beat = 0, small = 0;
    for (int t = 0; t < 40000; ++t) { const uint32_t b = e.beat; e.Tick(); if (e.beat != b) { ++at_beat; small += e.st[4].phase < 0x01000000u; } }
    CHECK(at_beat >= 4 && small == at_beat, "restart 100 %%: every beat starts the cycle again (%d of %d)", small, at_beat);
    static jf::Engine f; f.Init(); f.running = true; f.lane[4].restart = 0; f.ResetPosition(); Settle(f, (int)kBeat + 5);
    CHECK(f.st[4].phase > 0x3E000000u && f.st[4].phase < 0x42000000u, "restart 0: a quarter of the way after a beat");
    static jf::Engine g; g.Init(); g.running = true; g.lane[4].restart = 50; g.ResetPosition(); int r = 0, n = 0;
    for (int t = 0; t < 400000; ++t) { const uint32_t b = g.beat; g.Tick(); if (g.beat != b) { ++n; r += g.st[4].phase < 0x01000000u; } }
    CHECK(r > n / 4 && r < n * 3 / 4, "restart 50 %%: about half the beats (%d of %d)", r, n); }

  // ---- 5. Riser: while the X lanes are out a CV lane ramps up to its level
  { static jf::Engine e; e.Init(); e.running = true; e.lane[0].xdrop = 1; e.lane[5].riser = 2;   // 2 bars
    e.ResetPosition(); Settle(e, 100);
    CHECK(e.LevelGain(5) == 65536, "no X: full level");
    e.XPress(); Settle(e, 1);
    const int g0 = e.LevelGain(5); Settle(e, (int)(4 * kBeat));
    const int g1 = e.LevelGain(5); Settle(e, (int)(4 * kBeat) + 10);
    const int g2 = e.LevelGain(5);
    CHECK(g0 < 200 && abs(g1 - 32768) < 400 && g2 == 65536, "2 bars: 0, half after a bar, full after two (%d %d %d)", g0, g1, g2);
    CHECK(e.LevelGain(4) == 65536 && e.LevelGain(0) == 65536, "lanes without a riser: full");
    e.XPress(); Settle(e, (int)(4 * kBeat) + 10);
    CHECK(!e.x_drop && e.LevelGain(5) == 65536, "X back: full level");
    // it really scales the output
    static jf::Engine f; f.Init(); f.running = true; f.lane[0].xdrop = 1; f.lane[4].riser = 1; f.ResetPosition(); f.XPress();
    int early = 0, late = 0;
    for (int t = 0; t < (int)(8 * kBeat); ++t) { f.Tick(); const int a = abs(f.out[4]); if (t < kBeat / 2) early = std::max(early, a); if (t > 4 * kBeat + 10) late = std::max(late, a); }
    CHECK(early < 2 * kV && late > 9 * kV, "lane 5 sine (+-10 V): quiet at first, full after the bar (%d %d)", early, late); }

  // ---- 6. Drift on CV, and CV on the FX sets in the engine
  { static jf::Engine e; e.Init(); e.LoadKit(1); e.running = true; e.lane[0].drift = 10;
    Patch(e, 0, 1, jf::JM_DRIFT, 10, 0); e.cv_in[0] = 5 * kV; Settle(e);
    CHECK(e.eff[0].drift == 60 && e.lane[0].drift == 10 && (e.modded[0] >> jf::JM_DRIFT & 1), "DR on CV: 10 + 50 = 60, the knob stays (%d)", e.eff[0].drift);
    CHECK(!strcmp(jf::kModInfo[jf::JM_DRIFT].name, "DR") && jf::JM_DRIFT + 1 == jf::JM_MACRO0, "DR, then the macros");
    Patch(e, 2, jf::kModTargetFx, 1, 20, 10); Patch(e, 3, jf::kModTargetFx, 1, 0, 4); e.cv_in[2] = 0; Settle(e);
    CHECK(e.fx_on == 2 && fabsf(e.fx_u[1] - 0.7f) < 0.01f && e.fx_u[0] == 0.f, "two inputs on Glitch FX add up: 0.5 + 0.2 (%.3f)", e.fx_u[1]);
    CHECK(e.eff[1].prob == e.lane[1].prob, "an FX input moves no lane"); }

  // ---- 7. the ACID kit: lane 4 a 4FLOOR kick
  { static jf::Engine e; e.Init(); e.LoadKit(1);
    CHECK(e.lane[3].preset == 1 && e.lane[3].steps == 16 && e.lane[3].pulses == 4 && e.lane[3].prob == 100 && e.lane[3].type == jf::TYPE_TRIG,
          "ACID lane 4: 4FLOOR, Probability 100"); }

  // ---- 8. the CV page: JACK / LANE, J / L, and the status line in the lane pages' words
  { static A a; Setup(a, 1); jf::Engine &e = a.engine;
    a.page = A::PAGE_CV; a.cv_sel = 2; e.mod[2].src = jf::SourceCode(5, 2); e.mod[4].src = jf::SourceCode(9, 4); Draw(a);
    CHECK(Row(3).find("SR JACK6") == 0 && Row(2).find("J6") != std::string::npos && Row(2).find("L2") != std::string::npos, "SR JACK6, strip J6 and L2 (%s | %s)", Row(3).c_str(), Row(2).c_str());
    a.page = A::PAGE_LANE; a.lane_page = A::LP_MOD; a.mod_cursor = 2; Draw(a);
    CHECK(Has("J6") && !Has("I6") && screen().bad_chars == 0, "MOD page: J6");
    e.mod[2].src = 0; e.mod[4].src = 0;
    // every CV-steerable setting: the played value on the CV line reads as on its lane page
    int bad = 0, done = 0;
    for (int p = 0; p < jf::JM_MACRO0; ++p) {
      const int lp = A::LaneOf(p);
      int lane = -1;
      for (int l = 0; l < 8 && lane < 0; ++l) { int8_t list[A::P_COUNT]; const int n = a.BuildAll(l, list); for (int k = 0; k < n; ++k) if (list[k] == lp) lane = l; }
      if (lane < 0) { printf("     no lane shows setting %d\n", p); ++bad; continue; }
      for (int i = 0; i < 8; ++i) e.mod[i] = jf::ModSlot();
      Patch(e, 0, lane + 1, p, 0, p == jf::JM_BANK ? 12 : 4); Settle(e, 600);
      a.page = A::PAGE_CV; a.cv_sel = 0; a.rec_open = false; Draw(a);
      const std::string cv = Row(6);
      screen().clear(); a.lane_sel = (int8_t)lane; a.DrawLaneParam(99, lp, 31);
      const std::string row = Row(3);
      const size_t gt = cv.rfind('>');
      const std::string live = gt == std::string::npos ? "?" : cv.substr(gt + 1);
      const bool ok = row.size() >= live.size() && row.compare(row.size() - live.size(), live.size(), live) == 0 && row.find('*') != std::string::npos;
      if (!ok) { printf("     setting %s: CV line \"%s\", lane page \"%s\"\n", jf::kModInfo[p].name, cv.c_str(), row.c_str()); ++bad; }
      ++done;
    }
    CHECK(bad == 0 && done == jf::JM_MACRO0, "all %d settings: the CV line's played value = the lane page's (%d wrong)", done, bad);
    for (int i = 0; i < 8; ++i) e.mod[i] = jf::ModSlot();
    Patch(e, 0, 1, jf::JM_BANK, 0, 12); Settle(e, 600); a.page = A::PAGE_CV; Draw(a);
    CHECK(Has("L1 Bank A>C"), "Bank in letters: L1 Bank A>C (%s)", Row(6).c_str());
    Patch(e, 0, 3, jf::JM_WIDTH, 0, 4); Settle(e, 600); Draw(a);
    CHECK(Has("Trig length 10>30ms"), "Trig length 10>30ms (%s)", Row(6).c_str());
    Patch(e, 0, 5, jf::JM_SKEW, 0, 2); Settle(e, 600); Draw(a);
    CHECK(Has("L5 Skew 0>+20"), "Skew with its sign (%s)", Row(6).c_str());
    // TG: OFF, L1-L8, ALL, and FX only in the FX build
    a.cv_cursor = A::C_TARGET; e.mod[0] = jf::ModSlot();
    for (int i = 0; i < 12; ++i) a.EditCv(A::C_TARGET, 1);
#ifdef JF_FX
    CHECK(e.mod[0].target == jf::kModTargetFx && e.mod[0].param == 0, "FX build: TG ends on FX, PM MO");
    for (int i = 0; i < 5; ++i) a.EditCv(A::C_PARAM, 1);
    CHECK(e.mod[0].param == 3, "PM MO GL CH SP only (v8.4: Space FX)");
    Draw(a); CHECK(Has("TG FX") && Has("PM SP") && Has("FX Space 0>") && screen().bad_chars == 0, "FX on the CV page (%s)", Row(6).c_str());
#else
    CHECK(e.mod[0].target == jf::kModTargetAll, "no FX build: TG ends on ALL");
#endif
  }

  // ---- 9. GLOBAL: two columns, SWING, SYNC INT / EXT / MIDI, KIT (LOAD <kit>? / LOADED), MIDI OUT, SAVE? / SAVED
  { static A a; Setup(a, 0); a.page = A::PAGE_GLOBAL; a.gcursor = A::G_BPM; Draw(a);
    CHECK(Has("BPM  120.0") && Has("SWING 50%") && Has("SYNC INT") && Has("KIT 1 DRUMS") && Has("RESET") && Has("BANK A")
          && Has("MIDI OFF") && Has("SAVE v" JF_APP_VERSION) && !Has("LOAD") && screen().bad_chars == 0, "GLOBAL rows");
    int right = 0; for (int y = 30; y < 64; ++y) right += screen().px[y][127] == '#';
    CHECK(right == 0, "nothing reaches the right edge");
    { static const int order[8] = { A::G_BPM, A::G_SWING, A::G_SYNC, A::G_KIT, A::G_RESET, A::G_BANK, A::G_MIDI, A::G_SAVE };
      bool ok = true; for (int k = 0; k < 8; ++k) { ok &= a.gcursor == order[k]; Enc(a, true, 1); }
      ok &= a.gcursor == A::G_SAVE; CHECK(ok, "cursor: left column BPM SWING SYNC KIT, then right RESET BANK MIDI SAVE");
      a.gcursor = A::G_BPM; }
    // every row inverts on its own line, the right column at x 70
    { bool ok = true;
      for (int g = 0; g < A::G_COUNT; ++g) { a.gcursor = (int8_t)g; Draw(a); const bool r = g >= A::G_RESET;
        const int y = 31 + (r ? g - A::G_RESET : g) * 8 + 3; ok &= screen().px[y - 4][r ? 69 : 0] == '#' && screen().px[y - 4][r ? 0 : 69] != '#'; }
      CHECK(ok, "each row highlights in its own column"); a.gcursor = A::G_BPM; }
    Enc(a, true, 1); CHECK(a.gcursor == A::G_SWING, "BPM, then SWING");
    Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, 16); Enc(a, false, 20); CHECK(a.engine.swing == 75, "swing holds at 75");
    Enc(a, false, -40); CHECK(a.engine.swing == 50, "and at 50"); Enc(a, false, 12); Btn(a, OC::CONTROL_BUTTON_R);
    Draw(a); CHECK(Has("SWING 62%"), "SWING 62%%");
    Enc(a, true, 1); Btn(a, OC::CONTROL_BUTTON_R);
    Enc(a, false, 1); Draw(a);
    bool steps = a.engine.ext_sync && a.engine.ext_ppqn == 4 && Has("SYNC EXT") && a.SyncMode() == A::SYNC_EXT;
    Enc(a, false, 1); Draw(a);
    steps &= a.engine.ext_sync && a.engine.ext_ppqn == 24 && Has("SYNC MIDI") && a.SyncMode() == A::SYNC_MIDI;
    Enc(a, false, 1); steps &= a.SyncMode() == A::SYNC_MIDI;
    for (int k = 0; k < 3; ++k) Enc(a, false, -1); steps &= !a.engine.ext_sync && a.SyncMode() == A::SYNC_INT; Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(steps, "SYNC: INT, EXT (4 a beat), MIDI (24 a beat), held at both ends");
    // KIT: the right knob picks at once (no edit press), a press asks, a second press loads
    Enc(a, true, 1); CHECK(a.gcursor == A::G_KIT, "SYNC, then KIT");
    Enc(a, false, 1); Draw(a); CHECK(a.kit_sel == 1 && Has("KIT 2 ACID") && !a.EditMode(), "a turn picks the kit, no edit mode");
    Enc(a, false, 5); CHECK(a.kit_sel == 1, "held at the last kit");
    Btn(a, OC::CONTROL_BUTTON_R); Draw(a);
    CHECK(a.engine.lane[0].type == jf::TYPE_TRIG && Has("LOAD ACID?") && a.g_ask == A::G_KIT, "the first press asks LOAD ACID?");
    Enc(a, false, -1); Draw(a); CHECK(a.g_ask < 0 && a.kit_sel == 0 && Has("KIT 1 DRUMS"), "a turn cancels it (and picks)");
    Btn(a, OC::CONTROL_BUTTON_R); Enc(a, true, 1); CHECK(a.g_ask < 0 && a.gcursor == A::G_RESET, "the left knob cancels it too");
    Enc(a, true, -1); Enc(a, false, 1);
    Btn(a, OC::CONTROL_BUTTON_R); Btn(a, OC::CONTROL_BUTTON_R); Draw(a);
    CHECK(a.engine.lane[0].type == jf::TYPE_GATE && Has("LOADED"), "the second press loads: LOADED");
    Run(a, 17000); Draw(a); CHECK(!Has("LOADED") && Has("KIT 2 ACID"), "LOADED for about a second");
    { bool fits = true; a.kit_sel = 0; a.g_ask = A::G_KIT; Draw(a);
      for (int y = 30; y < 40; ++y) for (int x = 67; x < 70; ++x) fits &= screen().px[y][x] != '#' || x == 69;
      CHECK(Has("LOAD DRUMS?") && fits, "LOAD DRUMS? fits the left column"); a.g_ask = -1; a.kit_sel = 1; }
    // MIDI OUT: OFF, TRS, USB, BOTH, held at both ends
    a.gcursor = A::G_MIDI; Btn(a, OC::CONTROL_BUTTON_R);
    static const char *const mo[4] = { "MIDI TRS", "MIDI USB", "MIDI BOTH", "MIDI BOTH" };
    bool m = true; for (int k = 0; k < 4; ++k) { Enc(a, false, 1); Draw(a); m &= Has(mo[k]); }
    m &= a.midi_out_ == A::MO_BOTH; for (int k = 0; k < 4; ++k) Enc(a, false, -1); m &= a.midi_out_ == A::MO_OFF; Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(m, "MIDI OUT: OFF, TRS, USB, BOTH");
    a.gcursor = A::G_SAVE; const int saves = OC::save_count;
    Btn(a, OC::CONTROL_BUTTON_R); Draw(a); CHECK(OC::save_count == saves && Has("SAVE?"), "SAVE asks first");
    Btn(a, OC::CONTROL_BUTTON_R); Draw(a);
    CHECK(OC::save_count == saves + 1 && OC::save_isr_off && OC::CORE::app_isr_enabled && Has("SAVED"), "SAVE: saved with the tick off, then on again; SAVED");
    Btn(a, OC::CONTROL_BUTTON_R); Btn(a, OC::CONTROL_BUTTON_B); Btn(a, OC::CONTROL_BUTTON_A);
    CHECK(a.page == A::PAGE_GLOBAL && a.g_ask < 0 && OC::save_count == saves + 1, "a page change cancels a question"); }

  // ---- 10. the new lane rows
  { static A a; Setup(a, 1);
    int8_t l[A::P_COUNT]; int n;
    auto has = [&](int lane, int lp, int p) { n = a.BuildList(lane, l, lp); for (int k = 0; k < n; ++k) if (l[k] == p) return true; return false; };
    CHECK(has(0, A::LP_PATTERN, A::P_NUDGE) && has(0, A::LP_PATTERN, A::P_HUMAN) && has(2, A::LP_PATTERN, A::P_NUDGE), "GATE and TRIG: Nudge, Humanize");
    CHECK(!has(4, A::LP_PATTERN, A::P_NUDGE) && !has(1, A::LP_PATTERN, A::P_NUDGE), "not on a CV shape, not on a follower");
    CHECK(has(4, A::LP_SOUND, A::P_RESTART) && has(4, A::LP_SOUND, A::P_RISER) && !has(0, A::LP_SOUND, A::P_RISER) && !has(1, A::LP_SOUND, A::P_RISER),
          "CV shapes: Restart and Riser; not on step lanes");
    a.engine.lane[5].follow = 5; CHECK(!has(5, A::LP_SOUND, A::P_RESTART) && has(5, A::LP_SOUND, A::P_RISER), "a CV follower: Riser, no Restart");
    a.engine.lane[5].follow = 0;
    a.lane_sel = 0; a.EditLane(A::P_NUDGE, 50); CHECK(a.engine.lane[0].nudge == 30, "nudge holds at +30");
    a.EditLane(A::P_NUDGE, -100); CHECK(a.engine.lane[0].nudge == -30, "and -30");
    a.EditLane(A::P_HUMAN, 40); CHECK(a.engine.lane[0].human == 30, "humanize holds at 30");
    a.lane_sel = 4; a.EditLane(A::P_RISER, 1); a.EditLane(A::P_RISER, 1); a.EditLane(A::P_RISER, 1); a.EditLane(A::P_RISER, 1);
    CHECK(a.engine.lane[4].riser == 3, "riser OFF, 1, 2, 4 bars");
    auto text = [&](int lane, int p) { screen().clear(); a.lane_sel = (int8_t)lane; a.DrawLaneParam(99, p, 31); return Row(3); };
    a.engine.lane[0].nudge = 5;
    CHECK(text(0, A::P_NUDGE).find("Nudge") == 0 && text(0, A::P_NUDGE).find("+5ms") != std::string::npos, "Nudge +5ms");
    CHECK(text(0, A::P_HUMAN).find("Humanize") == 0 && text(0, A::P_HUMAN).find("30ms") != std::string::npos, "Humanize 30ms");
    a.engine.lane[4].restart = 40;
    CHECK(text(4, A::P_RESTART).find("40%") != std::string::npos && text(4, A::P_RISER).find("4BAR") != std::string::npos, "Restart 40%%, Riser 4BAR");
    a.engine.lane[4].riser = 0; CHECK(text(4, A::P_RISER).find("OFF") != std::string::npos, "Riser OFF");
    bool font = true;
    for (int lane = 0; lane < 8; ++lane) for (int lp = 0; lp < 2; ++lp) { n = a.BuildList(lane, l, lp);
      for (int k = 0; k < n; ++k) { screen().clear(); screen().bad_chars = 0; a.lane_sel = (int8_t)lane; a.DrawLaneParam(k, l[k], 31); font &= screen().bad_chars == 0 && Row(3).size() <= 21; } }
    CHECK(font, "every row draws in 21 characters with the firmware font"); }

  // ---- 11. SONG: Y keeps the bank playing
  { static A a; Setup(a, 0); jf::Engine &e = a.engine;
    a.page = A::PAGE_CV; a.cv_sel = 2; Hold(a, OC::CONTROL_BUTTON_R); a.rec_cursor = A::R_SONG; Btn(a, OC::CONTROL_BUTTON_R);
    Run(a, (int)(4 * kBeat * 9.2));                          // into bar 10: bank C
    CHECK(e.PlayingBank(0) == 2, "SONG: bank C in bar 10 (%d)", e.PlayingBank(0));
    Btn(a, OC::CONTROL_BUTTON_Y);
    bool banks = true; for (int l = 0; l < 8; ++l) banks &= e.LeaderOf(l) != l || (e.lane[l].bank == 2 && e.PlayingBank(l) == 2);
    Run(a, (int)(4 * kBeat * 3));
    for (int l = 0; l < 8; ++l) banks &= e.LeaderOf(l) != l || e.PlayingBank(l) == 2;
    CHECK(banks && e.mod[2].target == 0, "Y: the input is put back and every lane stays on C"); }

  // ---- 12. save format 10: swing, feel, macro amounts, locked patterns exactly; old formats
  { static A a; Setup(a, 1); jf::Engine &e = a.engine;
    e.swing = 62; e.lane[0].nudge = -7; e.lane[2].human = 12; e.lane[4].restart = 40; e.lane[5].riser = 2;
    e.lane[0].drift = 100; Run(a, 200000);                    // lane 1's 3PO pattern drifts
    e.lane[0].lock = 1; Run(a, 1000);
    uint32_t g0, a0, t0; int len0, pos0; e.PatternOf(0, g0, a0, t0, len0, pos0);
    int notes0[16]; for (int k = 0; k < 16; ++k) { int j; e.StepNote(1, k, notes0[k], j); }
    a.page = A::PAGE_PLAY; a.play_set = A::PS_ENERGY; a.lane_sel = 2; a.play_adj = true; a.play_all = false; a.play_grp = 0;
    for (int i = 0; i < 8; ++i) Enc(a, false, 1);             // lane 3 Energy 40 %
    CHECK(a.MacroAmount(0, 2) == 40, "Energy 40 %% on lane 3");
    uint8_t b[1024]; memset(b, 0, sizeof b); util::StreamBufferWriter w(b, sizeof b); const size_t n = a.SaveAppData(w);
    CHECK(n == 953 && b[0] == 10 && !w.overflow(), "953 bytes, format 10");
    static A r; Setup(r, 0); Run(r, 30000);                   // a different, valid pattern on every lane
    util::StreamBufferReader rd(b, n); CHECK(r.RestoreAppData(rd) == n, "reads it all");
    jf::Engine &q = r.engine; Run(r, 10);
    uint32_t g1, a1, t1; int len1, pos1; q.PatternOf(0, g1, a1, t1, len1, pos1);
    int notes1[16]; for (int k = 0; k < 16; ++k) { int j; q.StepNote(1, k, notes1[k], j); }
    CHECK(q.swing == 62 && q.lane[0].nudge == -7 && q.lane[2].human == 12 && q.lane[4].restart == 40 && q.lane[5].riser == 2, "feel back");
    CHECK(g1 == g0 && a1 == a0 && t1 == t0 && len1 == len0 && !memcmp(notes0, notes1, sizeof notes0), "the locked drifted pattern back exactly, notes too");
    CHECK(r.MacroAmount(0, 2) == 40 && q.lane[2].prob == e.lane[2].prob, "Energy 40 %% back: turning it back down returns the start");
    CHECK(r.SyncMode() == A::SYNC_INT && r.midi_out_ == A::MO_OFF, "SYNC INT, MIDI OFF back");
    { static A sm; Setup(sm, 0); sm.SetSyncMode(A::SYNC_MIDI); sm.midi_out_ = A::MO_USB;
      uint8_t bm[1024]; util::StreamBufferWriter wm(bm, sizeof bm); const size_t nm = sm.SaveAppData(wm);
      static A rs; Setup(rs, 0); util::StreamBufferReader rsd(bm, nm); rs.RestoreAppData(rsd);
      CHECK(nm == 953 && bm[3] == 2 && bm[4] == A::MO_USB && rs.SyncMode() == A::SYNC_MIDI && rs.engine.ext_ppqn == 24 && rs.midi_out_ == A::MO_USB,
            "SYNC MIDI and MIDI OUT USB saved in the old sync / PPQN bytes, back as they were"); }
    r.page = A::PAGE_PLAY; r.play_set = A::PS_ENERGY; r.lane_sel = 2; r.play_adj = true; for (int i = 0; i < 8; ++i) Enc(r, false, -1);
    CHECK(r.MacroAmount(0, 2) == 0 && q.lane[2].tie == 0, "... to the kit's Tie 0 (%d)", q.lane[2].tie);
    // format 9: no feel, straight, macros at 0, a locked lane built again from its seed
    uint8_t o[1024]; memcpy(o, b, 408); o[0] = 9;
    { uint8_t x[1024]; memcpy(x, o, 408); x[3] = 1; x[4] = 24;       // a v8.2 save on EXT at 24 a beat
      static A rx; Setup(rx, 0); rx.midi_out_ = A::MO_BOTH; util::StreamBufferReader rxd(x, 408); rx.RestoreAppData(rxd);
      CHECK(rx.SyncMode() == A::SYNC_EXT && rx.engine.ext_ppqn == 4 && rx.midi_out_ == A::MO_OFF, "an old EXT save: EXT (4 a beat), MIDI OFF");
      x[3] = 0; util::StreamBufferReader rxe(x, 408); rx.RestoreAppData(rxe); CHECK(rx.SyncMode() == A::SYNC_INT, "an old INT save: INT"); }
    static A r9; Setup(r9, 0); r9.engine.swing = 70; Run(r9, 30000);
    util::StreamBufferReader r9d(o, 408); CHECK(r9.RestoreAppData(r9d) == 408, "format 9 loads");
    Run(r9, 10); uint32_t g9, a9, t9; int l9, p9; r9.engine.PatternOf(0, g9, a9, t9, l9, p9);
    static jf::Engine fresh; fresh.Init(); fresh.LoadKit(1); fresh.lane[0] = r9.engine.lane[0]; fresh.lane[0].lock = 0; fresh.ResetPosition();
    uint32_t gf, af, tf; int lf, pf; fresh.PatternOf(0, gf, af, tf, lf, pf);
    CHECK(r9.engine.swing == 50 && r9.engine.lane[0].nudge == 0 && r9.MacroAmount(0, 2) == 0 && r9.engine.lane[0].lock == 1, "format 9: straight, no feel, macros 0");
    CHECK(g9 == gf && a9 == af && t9 == tf, "a locked lane from format 9 plays its seed's pattern, not what played before the load");
    // format 9 CV slots: the macros were one lower
    o[5 + 8 * 45 + 0] = 1; o[5 + 8 * 45 + 1] = 18;            // input 1: lane 1, old EN
    o[5 + 8 * 45 + 4] = 1; o[5 + 8 * 45 + 5] = 17;            // input 2: lane 1, DK
    o[5 + 8 * 45 + 8] = 10; o[5 + 8 * 45 + 9] = 1;            // input 3: target 10 in a format 9 save: not valid there
    static A rm; rm.Init(); util::StreamBufferReader rmd(o, 408); rm.RestoreAppData(rmd);
    CHECK(rm.engine.mod[0].param == jf::JM_ENERGY && rm.engine.mod[1].param == jf::JM_DECAY, "old EN is EN, DK stays DK");
#ifdef JF_FX
    CHECK(rm.engine.mod[2].target == jf::kModTargetFx, "FX build: target 10 is FX");
#else
    CHECK(rm.engine.mod[2].target == 0, "no FX build: target 10 is OFF");
#endif
    // garbage in format 10: everything held in range
    srand(83); bool fine = true;
    for (int k = 0; k < 100; ++k) { uint8_t g[1024]; for (auto &x : g) x = (uint8_t)rand(); g[0] = 10;
      static A rg; rg.Init(); rg.engine.running = true; util::StreamBufferReader rgd(g, 953); rg.RestoreAppData(rgd);
      fine &= rg.engine.swing >= 50 && rg.engine.swing <= 75 && rg.SyncMode() >= 0 && rg.SyncMode() < A::SYNC_COUNT && rg.midi_out_ < A::MO_COUNT;
      for (int l = 0; l < 8; ++l) fine &= abs(rg.engine.lane[l].nudge) <= 30 && rg.engine.lane[l].human <= 30 && rg.engine.lane[l].restart <= 100 && rg.engine.lane[l].riser <= 3;
      for (int m = 0; m < 4; ++m) for (int l = 0; l < 8; ++l) fine &= rg.macro_amt[m][l] >= 0 && rg.macro_amt[m][l] <= 100;
      Run(rg, 3000); for (int c = 0; c < 8; ++c) fine &= rg.outputs_[c] >= -15360 && rg.outputs_[c] <= 15360;
      for (int pg = 0; pg < 4; ++pg) { rg.page = (int8_t)pg; Draw(rg); fine &= screen().bad_chars == 0; } }
    CHECK(fine, "random format 10 data: held in range, draws"); }

  // ---- 14. MIDI out: 24 clocks a beat from the master position, Start / Stop, reset, OFF, tempo
  { static A a; Setup(a, 0); a.engine.running = false; OC::IOFrame f;
    a.midi_out_ = A::MO_BOTH; Run(a, 100);
    CHECK(a.midi_sent_[0] == 0 && a.midi_sent_[1] == 0 && a.midi_sent_[2] == 0, "stopped: nothing sent");
    a.engine.running = true;                                  // as Z does
    std::vector<int> at; uint32_t was = 0;
    for (int t = 0; t < 33333; ++t) { a.Process(&f); if (a.midi_sent_[0] != was) { at.push_back(t); was = a.midi_sent_[0]; } }
    CHECK(a.midi_log_[0] == 0xFA && a.midi_log_[1] == 0xF8 && at.size() && at[0] == 0, "Start, then the first clock in the same tick");
    CHECK(a.midi_sent_[0] == 96 && a.midi_sent_[1] == 1, "4 beats at 120 BPM: 96 clocks (%u), one Start", a.midi_sent_[0]);
    bool even = true; for (size_t k = 1; k < at.size(); ++k) even &= at[k] - at[k - 1] == 347 || at[k] - at[k - 1] == 348;
    CHECK(even, "a clock every 347 or 348 ticks (8333.3 / 24)");
    { bool ok = true; for (int i = 0; i < 96; ++i) ok &= (at[i] - (int)(i * kBeat / 24 + 0.999)) <= 1 && (at[i] - (int)(i * kBeat / 24)) >= 0;
      CHECK(ok, "each clock on its 24th of a beat, no drift"); }
    a.ToggleRun(); Run(a, 1); CHECK(a.midi_sent_[2] == 1, "Z stop: Stop");
    const uint32_t c0 = a.midi_sent_[0]; Run(a, 20000); CHECK(a.midi_sent_[0] == c0 && a.midi_sent_[2] == 1, "stopped: no clocks, one Stop");
    a.ToggleRun(); Run(a, 1); CHECK(a.midi_sent_[1] == 2 && a.midi_sent_[0] == c0 + 1, "Z run: Start and the first clock");
    Run(a, 4000); const uint32_t c1 = a.midi_sent_[0];
    f.clock[1] = true; a.Process(&f); f.clock[1] = false;     // trigger 2: reset while running
    CHECK(a.midi_sent_[1] == 3 && a.midi_sent_[0] == c1 + 1 && a.engine.MidiClock() == 0, "a reset while running: Start, then clock 0");
    a.page = A::PAGE_GLOBAL; a.gcursor = A::G_RESET; Btn(a, OC::CONTROL_BUTTON_R); Run(a, 2);
    CHECK(a.midi_sent_[1] == 4, "GLOBAL RESET: Start");
    a.midi_out_ = A::MO_OFF; const uint32_t s0 = a.midi_sent_[0] + a.midi_sent_[1] + a.midi_sent_[2];
    Run(a, 10000); a.ToggleRun(); Run(a, 10); a.ToggleRun(); Run(a, 10);
    CHECK(a.midi_sent_[0] + a.midi_sent_[1] + a.midi_sent_[2] == s0, "MIDI OUT OFF: nothing, also at run and stop");
    a.midi_out_ = A::MO_USB; const uint32_t st = a.midi_sent_[1], ck = a.midi_sent_[0]; Run(a, 8334);
    CHECK(a.midi_sent_[1] == st && a.midi_sent_[0] - ck >= 24 && a.midi_sent_[0] - ck <= 25, "turned on mid-song: no Start, the clocks carry on (%u)", a.midi_sent_[0] - ck);
    // tempo: one beat at 10, 120 and 330 BPM is 24 clocks
    for (int bpm : { 100, 1200, 3300 }) {
      a.engine.SetBpm10(bpm); a.engine.reset_req = 2; Run(a, 1); const uint32_t k0 = a.midi_sent_[0];
      const int beat = (int)(600000000.0 / bpm / 60.0);       // ticks a beat
      Run(a, beat - 2); CHECK(a.midi_sent_[0] - k0 == 23, "%d.%d BPM: 24 clocks a beat (%u)", bpm / 10, bpm % 10, a.midi_sent_[0] - k0 + 1); }
    a.engine.SetBpm10(1200); }

  // ---- 15. MIDI in: Start runs from step 1, clocks drive the position at 24 a beat, Stop stops
  { static A a; Setup(a, 0); a.engine.running = false; OC::IOFrame f; auto &m = HS::frame.MIDIState;
    m.start_q = 1; a.Process(&f); CHECK(!a.engine.running && !m.start_q, "SYNC INT: a MIDI Start is cleared, nothing runs");
    a.SetSyncMode(A::SYNC_MIDI); Run(a, 5);
    for (int t = 0; t < 2000; ++t) { f.clock[0] = (t % 100) == 0; a.Process(&f); }
    f.clock[0] = false; CHECK(!a.engine.running && a.engine.beat == 0 && a.engine.frac == 0, "trigger 1 does nothing on SYNC MIDI");
    m.clock_count = 0; m.start_q = 1; a.Process(&f);
    CHECK(a.engine.running && !m.start_q && a.engine.beat == 0, "MIDI Start: running from step 1");
    // 8 beats of clocks at 120 BPM, each read up to 40 ticks late by the main loop
    srand(7); int next = 0; uint32_t clocks = 0; double worst = 0, inc_err = 0;
    for (int t = 0; t < (int)(8 * kBeat) - 200; ++t) {
      if (t >= next) { m.clock_count = (uint8_t)((m.clock_count + 1) % 24); ++clocks; next = (int)(clocks * kBeat / 24) + rand() % 41; }
      a.Process(&f);
      if (t > 2 * kBeat) { const double pos = a.engine.beat + a.engine.frac / 4294967296.0, want = (t + 1) / kBeat;
        worst = std::max(worst, std::fabs(pos - want)); }
    }
    inc_err = std::fabs((double)a.engine.ext_inc_ / (4294967296.0 / kBeat) - 1.0);
    CHECK(worst < 0.05, "position within 1/20 beat of the clocks (worst %.3f beat)", worst);
    CHECK(inc_err < 0.03, "tempo within 3 %% of 120 BPM (%.1f %%)", inc_err * 100);
    { const uint32_t b0 = a.engine.beat; m.clock_count = (uint8_t)((m.clock_count + 2) % 24); a.Process(&f);
      CHECK(a.engine.beat == b0 || a.engine.beat == b0 + 1, "two clocks read at once: both counted, no jump"); }
    m.stop_q = 1; a.Process(&f); Run(a, 2);
    CHECK(!a.engine.running && !m.stop_q && a.engine.beat == 0 && a.engine.frac == 0, "MIDI Stop: stopped, back at step 1");
    { const uint32_t f0 = a.engine.frac; for (int k = 0; k < 30; ++k) { m.clock_count = (uint8_t)((m.clock_count + 1) % 24); Run(a, 347); }
      CHECK(!a.engine.running && a.engine.frac == f0, "stopped: clocks move nothing"); }
    // MIDI in and out together: Start comes back out, clocks follow
    a.midi_out_ = A::MO_TRS; m.clock_count = 0; m.start_q = 1; a.Process(&f);
    CHECK(a.midi_sent_[1] == 1 && a.midi_sent_[0] == 1, "SYNC MIDI with MIDI OUT: Start and clock 0 go out");
    a.SetSyncMode(A::SYNC_INT); a.page = A::PAGE_GLOBAL; Draw(a); CHECK(Has("SYNC INT"), "back to INT"); }

#ifdef JF_FX
  // ---- 13. FX build: Y on Morph FX, hold Y, CV on the sets
  { static A a; Setup(a, 0); Run(a, 50); a.page = A::PAGE_PLAY; a.play_set = A::PS_MORPH;
    for (int i = 0; i < 4; ++i) Enc(a, false, -1);           // Morph: DARK 20
    Hold(a, OC::CONTROL_BUTTON_L); for (int i = 0; i < 2; ++i) Enc(a, false, 1);   // Glitch: 1/8
    while (a.fx_.morph_set() != fx::Page::SET_MORPH) Hold(a, OC::CONTROL_BUTTON_L);   // back to Morph
    const uint32_t fo = a.engine.freakout_at;
    Btn(a, OC::CONTROL_BUTTON_Y); CHECK(a.fx_.set_pos(0) == 0 && a.fx_.set_pos(1) == 25, "short Y: only Morph FX clean");
    Btn(a, OC::CONTROL_BUTTON_Y); CHECK(a.fx_.set_pos(0) == -20, "short Y again: back");
    Hold(a, OC::CONTROL_BUTTON_Y); CHECK(a.fx_.set_pos(0) == 0 && a.fx_.set_pos(1) == 0 && a.engine.freakout_at == fo, "hold Y: all clean, no FREAKOUT");
    Hold(a, OC::CONTROL_BUTTON_Y); CHECK(a.fx_.set_pos(0) == -20 && a.fx_.set_pos(1) == 25, "hold Y again: all back");
    a.play_set = A::PS_SEED; Hold(a, OC::CONTROL_BUTTON_Y); CHECK(a.engine.freakout_at != fo, "on the other rows hold Y is still FREAKOUT");
    a.play_set = A::PS_MORPH;
    Patch(a.engine, 6, jf::kModTargetFx, 0, 0, 4); Run(a, 100); a.Loop(); Draw(a);
    CHECK(a.fx_.set_pos(0) == 20 && a.fx_.cv_moves() && Has("*LIFT 20%"), "CV +20 %% on Morph: plays LIFT 20, shows *LIFT 20%% (%s)", Row(6).c_str());
    Patch(a.engine, 6, jf::kModTargetFx, 1, 0, 2); Run(a, 100); a.Loop();
    CHECK(a.fx_.set_pos(1) == 25 || a.fx_.set_pos(1) == 50, "Glitch on CV");
    const int before = a.fx_.set_pos(1); a.engine.mod[6].offset = 8; Run(a, 100); a.Loop();
    CHECK(a.fx_.set_pos(1) == before, "Glitch waits for the beat");
    Run(a, (int)kBeat + 10); a.Loop();
    CHECK(a.fx_.set_pos(1) == fx::GlitchSnap(25 + 80), "... and lands on it: the nearest step (%d)", a.fx_.set_pos(1)); }
#endif

  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails;
}
