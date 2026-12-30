// v8.2: lane patching (SR: each CV input reads its own jack, another jack or a lane's output),
// recipes (hold right on the CV page, Y undoes), the played value on PLAY (*40>72% and a notch in
// the bars), full names on the CV status line and the MOD page, save format 9 (953 bytes).
// g++ -std=c++17 -Istub -I.. v82_test.cc -o v82_test && ./v82_test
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
static void Ev(A &a, UI::EventType t, int c) { UI::Event e{t, (uint16_t)c, 0}; a.HandleButtonEvent(e); }
static void Btn(A &a, int c) { Ev(a, UI::EVENT_BUTTON_DOWN, c); Ev(a, UI::EVENT_BUTTON_PRESS, c); }
static void HoldR(A &a) { Ev(a, UI::EVENT_BUTTON_DOWN, OC::CONTROL_BUTTON_R); Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_R); Ev(a, UI::EVENT_BUTTON_LONG_RELEASE, OC::CONTROL_BUTTON_R); }
static bool Has(const char *t) { for (auto &r : screen().text) if (r.find(t) != std::string::npos) return true; return false; }
static std::string Row(int r) { std::string s = screen().text[r]; while (!s.empty() && s.back() == ' ') s.pop_back(); return s; }
static int Lit(int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) n += screen().px[y][x] == '#'; return n; }
static void Draw(A &a) { screen().clear(); screen().bad_chars = 0; a.DrawMenu(); }
static void Settle(jf::Engine &e, int ticks = 4000) { for (int t = 0; t < ticks; ++t) e.Tick(); }
static void Setup(A &a, int kit = 0) { a.Init(); a.engine.LoadKit(kit); a.ApplyScales(); a.engine.ResetPosition(); a.engine.running = true; }
static void Patch(jf::Engine &e, int in, int target, int param, int atten = 20, int offset = 0, int src = 0) {
  e.mod[in].target = (uint8_t)target; e.mod[in].param = (uint8_t)param; e.mod[in].atten = (int8_t)atten;
  e.mod[in].offset = (int8_t)offset; e.mod[in].src = (uint8_t)src;
}
static int LaneSrc(int l) { return jf::kLanes + l + 1; }   // the stored code of lane l as a source
// Lane l as a steady voltage: a CV square at width 100 is +1 the whole cycle, so it sits at level/10 V.
static void Steady(jf::Engine &e, int l, int level) {
  e.SetType(l, jf::TYPE_CV); e.lane[l].shape = jf::SHAPE_SQUARE; e.lane[l].width = 100; e.lane[l].level = (int8_t)level;
  e.lane[l].follow = 0; e.ApplyPreset(l, jf::kEuclidOff); e.lane[l].prob = 100; e.lane[l].mute = 0; e.st[l].resync = true;
}

int main() {
  // ---- 1. the source codes
  { jf::ModSlot m;
    CHECK(m.src == 0 && jf::SourceIndex(m, 3) == 3, "a plain slot reads its own jack");
    for (int s = 0; s < 8; ++s) for (int k = 0; k < 16; ++k) {
      m.src = jf::SourceCode(k, s);
      CHECK(jf::SourceIndex(m, s) == k && (k != s || m.src == 0), "slot %d source %d round trip (code %d)", s, k, m.src);
    }
    m.src = 99; CHECK(jf::SourceIndex(m, 5) == 5, "a bad code reads its own jack"); }

  // ---- 2. the engine reads the source: jack, lane, mute, X drop, one tick late
  { static jf::Engine e; e.Init(); e.running = true;
    Steady(e, 5, 50); Settle(e, 50);
    CHECK(e.out[5] == 5 * kV, "lane 6 steady at +5 V (%d)", e.out[5]);
    Patch(e, 2, 1, jf::JM_PROB, 20, 0, LaneSrc(5));       // input 3 reads lane 6 -> PB of lane 1
    e.lane[0].prob = 0; e.cv_in[2] = -5 * kV;             // its own jack says -5 V: ignored
    Settle(e);
    CHECK(e.SourceRaw(2) == 5 * kV && e.eff[0].prob == 100, "lane source: +5 V at 100 %% = the whole range (PB %d)", e.eff[0].prob);
    e.lane[5].mute = 1; Settle(e);
    CHECK(e.SourceRaw(2) == 0 && e.eff[0].prob == 0, "a muted source lane reads 0 V (PB %d)", e.eff[0].prob);
    e.lane[5].mute = 0; e.lane[5].xdrop = 1; e.XPress(); Settle(e);
    CHECK(e.XOut(5) && e.SourceRaw(2) == 0 && e.eff[0].prob == 0, "an X-dropped source lane reads 0 V");
    e.XPress(); e.running = false; e.XPress(); e.XPress(); e.running = true; e.lane[5].xdrop = 0; e.x_drop = 0; e.x_ret = 0; Settle(e);
    CHECK(e.eff[0].prob == 100, "back in: the routing comes back (PB %d)", e.eff[0].prob);
    // a jack: input 3 reads jack 6
    e.mod[2].src = jf::SourceCode(5, 2); e.cv_in[5] = (int)(2.5 * kV); e.cv_in[2] = 5 * kV; Settle(e);
    CHECK(e.SourceRaw(2) == (int)(2.5 * kV) && abs(e.eff[0].prob - 50) <= 1, "jack 6 into input 3: +2.5 V = 50 (%d)", e.eff[0].prob);
    // one tick late: the source is the output before this tick's lanes are worked out
    e.mod[2].src = (uint8_t)LaneSrc(5); Settle(e, 16);
    const int32_t before = e.out[5]; e.lane[5].level = -50; e.ApplyMods();
    CHECK(e.SourceRaw(2) == before, "the routed value is last tick's output");
    // the routed lane still plays at its jack
    Settle(e, 50); CHECK(e.out[5] == -5 * kV, "lane 6 still plays (%d)", e.out[5]);
    // a lane on itself: lane 6's Level from lane 6, stays in range for a long run
    Steady(e, 5, 50); Patch(e, 2, 6, jf::JM_LEVEL, -20, 0, LaneSrc(5));
    bool ok = true; for (int t = 0; t < 200000; ++t) { e.Tick(); ok &= e.out[5] >= e.out_min && e.out[5] <= e.out_max && e.eff[5].level >= -100 && e.eff[5].level <= 100; }
    CHECK(ok, "a lane on its own Level stays in range"); }

  // ---- 3. lane 7 into Focus, as the v8.1 module test with a cable (AT 65 %, OS 55 %)
  { static A a; Setup(a, 1); jf::Engine &e = a.engine;
    Steady(e, 6, 52);                                     // +5.2 V
    Patch(e, 7, 2, jf::JM_FOCUS, 13, 11, LaneSrc(6)); Settle(e);
    CHECK(e.cv_macro[1][jf::MC_FOCUS] == 100, "+5.2 V: +100 %% (%d)", e.cv_macro[1][jf::MC_FOCUS]);
    e.lane[6].level = -1; Settle(e);                      // -0.1 V
    CHECK(e.cv_macro[1][jf::MC_FOCUS] == 54, "-0.1 V: +54 %% (%d)", e.cv_macro[1][jf::MC_FOCUS]); }

  // ---- 4. the CV page: SR first, edits, screen
  { static A a; Setup(a, 1); jf::Engine &e = a.engine;
    a.page = A::PAGE_CV; a.cv_sel = 2; a.cv_cursor = 0;
    CHECK(A::C_SOURCE == 0 && A::C_TARGET == 1 && A::C_COUNT == 5, "SR is the first of 5 fields");
    Draw(a); CHECK(Row(3).find("SR JACK3") == 0 && Row(3).find("TG OFF") == 10, "row 1: SR JACK3 / TG OFF (v8.3 names) (%s)", Row(3).c_str());
    CHECK(Row(4).find("PM DN") == 0 && Row(4).find("AT 100%") == 10, "row 2: PM / AT (%s)", Row(4).c_str());
    CHECK(Row(5).find("OS 0%") == 0 && Row(5).find("+0.0V") == 10, "row 3: OS / source volts (%s)", Row(5).c_str());
    CHECK(Has("NOT USED") && screen().bad_chars == 0, "status: NOT USED");
    Btn(a, OC::CONTROL_BUTTON_R);                         // edit SR
    for (int i = 0; i < 4; ++i) Enc(a, false, 1);         // IN3 -> IN7
    CHECK(jf::SourceIndex(e.mod[2], 2) == 6, "SR IN7");
    for (int i = 0; i < 6; ++i) Enc(a, false, 1);         // -> L5
    CHECK(jf::SourceIndex(e.mod[2], 2) == 12, "SR L5 (%d)", jf::SourceIndex(e.mod[2], 2));
    Draw(a); CHECK(Row(3).find("SR LANE5") == 0, "shows SR LANE5 (%s)", Row(3).c_str());
    for (int i = 0; i < 20; ++i) Enc(a, false, 1);
    CHECK(jf::SourceIndex(e.mod[2], 2) == 15, "stops at L8");
    for (int i = 0; i < 30; ++i) Enc(a, false, -1);
    CHECK(jf::SourceIndex(e.mod[2], 2) == 0, "stops at IN1");
    Enc(a, false, 1); Enc(a, false, 1); CHECK(e.mod[2].src == 0, "back on IN3 = its own jack (code 0)");
    for (int i = 0; i < 10; ++i) Enc(a, false, 1);        // L5
    Btn(a, OC::CONTROL_BUTTON_R);
    // the strip names the source; own jacks keep their level bar
    Draw(a); CHECK(Row(2).substr(32 / 6, 2) == "L5", "strip: input 3 reads L5 (%s)", Row(2).c_str());
    CHECK(Lit(16 * 3 + 2, 21, 16 * 3 + 13, 25) > 0, "input 4 still has its level bar");
    // status line in full words; source volts from lane 5
    Patch(e, 2, 2, jf::JM_PROB, 20, 0, LaneSrc(4));
    Steady(e, 4, 25); e.lane[1].prob = 40; Settle(e);
    Draw(a);
    CHECK(Has("L2 Probability 40>90") && Row(5).find("+2.5V") == 10, "L2 Probability 40>90 and +2.5V (%s / %s)", Row(6).c_str(), Row(5).c_str());
    e.lane[1].prob = 100; Settle(e); Draw(a);
    CHECK(Row(6) == "Probability 100>100", "a long line drops L2 (%s)", Row(6).c_str());
    Patch(e, 2, 2, jf::JM_FOCUS, 20, 0, LaneSrc(4)); Settle(e); Draw(a);
    CHECK(Has("L2 Focus +50%"), "macro: L2 Focus +50%% (%s)", Row(6).c_str());
    Patch(e, 2, jf::kModTargetAll, jf::JM_OCTJ, 20, 0, LaneSrc(4)); Settle(e); Draw(a);
    CHECK(Row(6).find("ALL Octave jump") == 0 || Row(6).find("Octave jump") == 0, "ALL Octave jump (%s)", Row(6).c_str());
    Patch(e, 2, 1, jf::JM_WIDTH, 20, 0, 0); a.engine.LoadKit(0); Settle(e); Draw(a);
    CHECK(Has("Trig length 10>10ms"), "a TRIG lane's Width reads Trig length, in ms (v8.3) (%s)", Row(6).c_str());
    // every source, target and setting drawn: inside 21 characters, font ok
    bool fit = true; int bad = 0;
    for (int k = 0; k < 16; ++k) for (int t = 0; t <= jf::kModTargetAll; ++t) for (int p = 0; p < jf::JM_COUNT; ++p) {
      Patch(e, 2, t, p, 40, -20, jf::SourceCode(k, 2)); e.ApplyMods(); Draw(a);
      bad += screen().bad_chars; for (int r = 3; r <= 6; ++r) fit &= Row(r).size() <= 21;
    }
    CHECK(fit && bad == 0, "every CV page line fits and draws (%d bad)", bad); }

  // ---- 5. MOD page: the source at the end of the row, the input named in full
  { static A a; Setup(a, 1); jf::Engine &e = a.engine;
    a.page = A::PAGE_LANE; a.lane_page = A::LP_MOD; a.lane_sel = 1; a.mod_cursor = 2 * A::MF_COUNT;
    Patch(e, 2, 2, jf::JM_PROB, 20, 4, LaneSrc(4));
    Draw(a); CHECK(Row(2) == "Input 3: Probability", "strip: Input 3: Probability (%s)", Row(2).c_str());
    bool row = false; for (int r = 3; r <= 6; ++r) row |= Row(r).find("3 PB") == 0 && Row(r).size() == 21 && Row(r).substr(19) == "L5";
    CHECK(row, "row 3 ends with L5");
    a.mod_cursor = 3 * A::MF_COUNT; Draw(a); CHECK(Row(2) == "Input 4: not used", "free input (%s)", Row(2).c_str());
    Patch(e, 3, 6, jf::JM_LEVEL); Draw(a); CHECK(Row(2) == "Input 4: on lane 6", "another lane's input (%s)", Row(2).c_str());
    Patch(e, 3, jf::kModTargetAll, jf::JM_OCTJ); Draw(a); CHECK(Row(2) == "Input 4: Octave jump", "an ALL input (%s)", Row(2).c_str());
    int bad = 0; bool fit = true;
    for (int l = 0; l < 8; ++l) for (int p = 0; p < jf::JM_COUNT; ++p) for (int c = 0; c < 8 * A::MF_COUNT; ++c) {
      a.lane_sel = (int8_t)l; a.mod_cursor = (int8_t)c; Patch(e, c / A::MF_COUNT, jf::kModTargetAll, p, -40, -20, LaneSrc(7));
      Draw(a); bad += screen().bad_chars; for (int r = 2; r <= 6; ++r) fit &= Row(r).size() <= 21;
    }
    CHECK(fit && bad == 0, "every MOD page row fits and draws (%d bad)", bad);
    // the offset highlight stays clear of the source
    a.lane_sel = 1; a.mod_cursor = 2 * A::MF_COUNT + A::MF_OFFSET; Patch(e, 2, 2, jf::JM_PROB, 20, 20, LaneSrc(4));
    Draw(a); bool clear = true; for (int r = 3; r <= 6; ++r) if (Row(r).find("3 PB") == 0) { const int y = r * 8; clear = Lit(113, y - 1, 113, y + 7) == 0; }
    CHECK(clear, "offset highlight ends before x 114"); }

  // ---- 6. recipes
  { static A a; Setup(a, 0); jf::Engine &e = a.engine;   // DRUMS: no pitch lane
    a.page = A::PAGE_CV; a.cv_sel = 0;
    HoldR(a); CHECK(a.rec_open, "hold right opens the list");
    Draw(a); CHECK(Has("BREATHE") && Has("L5>EN ALL") && Has("Into input 1") && screen().bad_chars == 0, "the list (%s)", Row(3).c_str());
    Enc(a, false, 1); Draw(a); CHECK(Has("OPEN UP") && Has("--") && Has("No pitch lane"), "OPEN UP without a pitch lane");
    const jf::ModSlot was = e.mod[0];
    Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(a.rec_open && e.mod[0].target == was.target && a.rec_in < 0, "OPEN UP loads nothing then");
    for (int i = 0; i < 10; ++i) Enc(a, false, 1);
    CHECK(a.rec_cursor == A::R_SONG, "stops on SONG");
    int bad = 0;
    for (int r = 0; r < A::R_COUNT; ++r) { a.rec_cursor = (int8_t)r; Draw(a); bad += screen().bad_chars; for (int k = 3; k <= 6; ++k) CHECK(Row(k).size() <= 21, "recipe row fits"); }
    CHECK(bad == 0, "the list draws");
    HoldR(a); CHECK(!a.rec_open, "hold right closes it");
    // BREATHE into input 1
    HoldR(a); a.rec_cursor = A::R_BREATHE; Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(!a.rec_open && jf::SourceIndex(e.mod[0], 0) == 12 && e.mod[0].target == jf::kModTargetAll && e.mod[0].param == jf::JM_ENERGY
          && e.mod[0].atten == 5 && e.mod[0].offset == 10, "BREATHE: L5 > EN ALL, AT 25 %% (lane 5 is +-10 V), OS +50 %%");
    int lo = 100, hi = 0; for (int t = 0; t < 140000; ++t) { e.Tick(); if ((t & 255) == 0) { lo = std::min(lo, (int)e.cv_macro[0][0]); hi = std::max(hi, (int)e.cv_macro[0][0]); } }
    CHECK(lo <= 2 && hi >= 98, "Energy breathes 0..100 %% over a bar (%d..%d)", lo, hi);
    Draw(a); CHECK(Has("SR LANE5") && Has("ALL Energy +"), "the CV page shows it (%s)", Row(6).c_str());
    Btn(a, OC::CONTROL_BUTTON_Y);
    CHECK(e.mod[0].target == was.target && e.mod[0].param == was.param && e.mod[0].src == 0, "Y undoes it");
    Btn(a, OC::CONTROL_BUTTON_Y); CHECK(e.mod[0].target == was.target, "Y again: nothing more");
    // GENERATE, CHAOS
    a.cv_sel = 3; HoldR(a); a.rec_cursor = A::R_GENERATE; Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(jf::SourceIndex(e.mod[3], 3) == 15 && e.mod[3].target == 1 && e.mod[3].param == jf::JM_SEED && e.mod[3].atten == 5, "GENERATE: L8 > SD L1");
    a.cv_sel = 4; HoldR(a); a.rec_cursor = A::R_CHAOS; Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(jf::SourceIndex(e.mod[4], 4) == 14 && e.mod[4].target == 7 && e.mod[4].param == jf::JM_SKEW && e.mod[4].atten == 8, "CHAOS: L7 > SK L7, AT 40 %% (lane 7 is +-6 V)");
    lo = 100; hi = -100; for (int t = 0; t < 300000; ++t) { e.Tick(); if ((t & 255) == 0) { lo = std::min(lo, (int)e.eff[6].skew); hi = std::max(hi, (int)e.eff[6].skew); } }
    CHECK(lo < -20 && hi > 20 && lo >= -100 && hi <= 100, "lane 7's skew wanders (%d..%d)", lo, hi);
    Btn(a, OC::CONTROL_BUTTON_Y); CHECK(e.mod[4].target == 0 && e.mod[3].target == 1, "Y undoes only the last one");
    // with a pitch lane: OPEN UP goes to it
    { static A b; Setup(b, 1); b.page = A::PAGE_CV; b.cv_sel = 6; HoldR(b); b.rec_cursor = A::R_OPENUP;
      Draw(b); CHECK(Has("L6>FO L2"), "OPEN UP: L6>FO L2");
      Btn(b, OC::CONTROL_BUTTON_R);
      CHECK(jf::SourceIndex(b.engine.mod[6], 6) == 13 && b.engine.mod[6].target == 2 && b.engine.mod[6].param == jf::JM_FOCUS && b.engine.mod[6].offset == 10, "OPEN UP loaded"); }
    // DUCK: lane 8 becomes an envelope on lane 1's hits; Y puts lane 8 back exactly
    { static A b; Setup(b, 0); jf::Engine &f = b.engine; b.page = A::PAGE_CV; b.cv_sel = 1;
      f.lane[7].seed = 4242; f.lane[7].mute = 0;
      const jf::LaneSettings keep = f.lane[7];
      HoldR(b); b.rec_cursor = A::R_DUCK; Draw(b); CHECK(Has("L8>LV L5") && Has("Lane 8: env on lane 1"), "DUCK in the list");
      Btn(b, OC::CONTROL_BUTTON_R);
      CHECK(f.lane[7].type == jf::TYPE_CV && f.lane[7].shape == jf::SHAPE_EXP_ENV && f.lane[7].follow == 1 && f.lane[7].level == 50, "lane 8 = an envelope following lane 1");
      CHECK(jf::SourceIndex(f.mod[1], 1) == 15 && f.mod[1].target == 5 && f.mod[1].param == jf::JM_LEVEL && f.mod[1].atten == -10, "L8 > LV L5, -50 %%");
      int dmin = 100, dmax = -100; for (int t = 0; t < 70000; ++t) { f.Tick(); dmin = std::min(dmin, (int)f.eff[4].level); dmax = std::max(dmax, (int)f.eff[4].level); }
      CHECK(dmin <= 20 && dmax == 100, "lane 5's Level ducks on the kicks (%d..%d)", dmin, dmax);
      Btn(b, OC::CONTROL_BUTTON_Y);
      CHECK(!memcmp(&f.lane[7], &keep, sizeof keep) && f.mod[1].target == 0, "Y: lane 8 and the input back as they were"); }
    // SONG: banks A, B, C, D four bars each, every 16 bars
    { static A b; Setup(b, 0); jf::Engine &f = b.engine; b.page = A::PAGE_CV; b.cv_sel = 5;
      for (int l = 0; l < 8; ++l) f.SelectBank(l, 0);
      HoldR(b); b.rec_cursor = A::R_SONG; Btn(b, OC::CONTROL_BUTTON_R);
      CHECK(f.lane[7].shape == jf::SHAPE_TRAPEZOID && f.lane[7].att == 100 && f.lane[7].dec == 1 && f.lane[7].ratio == jf::FindRatio(1, 64) && f.mod[5].param == jf::JM_BANK && f.mod[5].target == jf::kModTargetAll, "SONG loaded");
      Settle(f, 100); f.ResetPosition();
      std::string seq; int last_beat = -1;
      for (long t = 0; t < 1100000 && seq.size() < 32; ++t) {
        f.Tick();
        const int beat = (int)f.beat;
        if (beat != last_beat && (beat & 3) == 1) seq += (char)('A' + f.PlayingBank(0));   // the bank each bar plays
        last_beat = beat;
      }
      CHECK(seq == "AAAABBBBCCCCDDDDAAAABBBBCCCCDDDD", "SONG: %s", seq.c_str());
      // stopped mid-song: lane 8 rests at 0 V, so the start is bank A
      Settle(f, 800000); b.ToggleRun(); Settle(f, 2000);
      CHECK(f.PlayingBank(0) == 0 && f.out[7] == 0, "stopped: bank A (%c)", 'A' + f.PlayingBank(0));
      b.ToggleRun(); Settle(f, 20000); CHECK(f.PlayingBank(0) == 0, "started: bar 1 on A");
      // any tempo: still four bars each
      f.SetBpm10(3300); Settle(f, 100); f.ResetPosition(); seq.clear(); last_beat = -1;
      for (long t = 0; t < 400000 && seq.size() < 16; ++t) { f.Tick(); const int beat = (int)f.beat; if (beat != last_beat && (beat & 3) == 1) seq += (char)('A' + f.PlayingBank(0)); last_beat = beat; }
      CHECK(seq == "AAAABBBBCCCCDDDD", "SONG at 330 BPM: %s", seq.c_str());
      Btn(b, OC::CONTROL_BUTTON_Y); CHECK(f.mod[5].target == 0 && f.lane[7].shape == jf::SHAPE_RANDOM, "Y: lane 8 back to random"); }
    // leaving the page closes the list; Y closes it too
    a.page = A::PAGE_CV; HoldR(a); Btn(a, OC::CONTROL_BUTTON_DOWN); CHECK(!a.rec_open && a.page == A::PAGE_GLOBAL, "B closes the list");
    a.page = A::PAGE_CV; HoldR(a); Btn(a, OC::CONTROL_BUTTON_Y); CHECK(!a.rec_open, "Y closes it");
    // a left turn still picks the input while the list is open
    HoldR(a); Enc(a, true, 1); CHECK(a.rec_open && a.cv_sel == 5, "left turn picks the input (%d)", a.cv_sel);
    HoldR(a); }

  // ---- 7. PLAY: knob > played, the notch
  { static A a; Setup(a, 1); jf::Engine &e = a.engine;
    a.page = A::PAGE_PLAY; a.play_set = A::PS_PROB; a.play_all = false; a.play_grp = 0; a.lane_sel = 2;   // lane 3, TRIG
    e.lane[2].prob = 40;
    Draw(a); CHECK(Has("40%") && !Has("*"), "no CV: 40%%");
    Steady(e, 4, 16); Patch(e, 0, 3, jf::JM_PROB, 20, 0, LaneSrc(4)); Settle(e);   // +1.6 V = +32
    Draw(a); CHECK(Has("*40>72%") && screen().bad_chars == 0, "PLAY: *40>72%% (%s)", Row(6).c_str());
    // the bar stays the knob (40 % = 6 px), the notch at 72 % (11 px) across it: lit at its ends
    const int x = 2 * 16;
    CHECK(Lit(x + 5, 42, x + 10, 47) == 36, "bar = knob, 6 px");
    CHECK(Lit(x + 3, 48 - 11, x + 3, 48 - 11) == 1 && Lit(x + 12, 48 - 11, x + 12, 48 - 11) == 1 && Lit(x + 3, 48 - 6, x + 3, 48 - 6) == 0, "notch at 11 px");
    CHECK(Lit(16 + 3, 30, 16 + 3, 48) == 0, "no notch on a lane CV does not move");
    // Loop and Density read plain, OFF for loop 0
    a.play_set = A::PS_LOOP; a.lane_sel = 2; e.lane[2].loop = 0; Patch(e, 0, 3, jf::JM_PROB, 20, 0, 0);
    e.mod[1] = jf::ModSlot(); Settle(e); Draw(a); CHECK(Has("OFF") && !Has("*"), "Loop OFF");
    // a macro on CV moves a plain setting: Space on CV pushes Probability down
    a.play_set = A::PS_PROB; Patch(e, 1, 3, jf::JM_SPACE, 20, 10); Settle(e);
    Draw(a); CHECK(Has("*40>20%"), "Space 50 %% on CV: *40>20%% (%s)", Row(6).c_str());
    a.play_set = A::PS_LOOP; Draw(a); CHECK(Has("*OFF>10"), "Space on Loop OFF: *OFF>10 (%s)", Row(6).c_str());
    // the macro itself: knob 40 %, CV 50 % plays as 70 %
    a.play_set = A::PS_SPACE; a.play_adj = true; for (int i = 0; i < 8; ++i) Enc(a, false, 1);
    Settle(e); Draw(a); CHECK(Has("*40>70%"), "Space knob 40 + CV 50 = *40>70%% (%s)", Row(6).c_str());
    // every setting on every lane under CV: fits, font ok
    int bad = 0; bool fit = true;
    for (int ps = 0; ps < A::PS_COUNT; ++ps) for (int l = 0; l < 8; ++l) {
      a.play_set = (int8_t)ps; a.lane_sel = (int8_t)l; Patch(e, 1, jf::kModTargetAll, A::PlayMod(ps) >= 0 ? A::PlayMod(ps) : 0, 40, 20);
      e.ApplyMods(); Draw(a); bad += screen().bad_chars; fit &= Row(6).size() <= 21;
      if (Row(6).size() >= 2) { int name = (int)strlen(A::PlayName(ps)); const bool apart = Row(6).find_first_not_of(' ', name) >= (size_t)name + 1; if (!apart) printf("  tight: %s\n", Row(6).c_str()); fit &= apart; }
    }
    CHECK(fit && bad == 0, "every PLAY bottom row fits, name and value apart (%d bad)", bad); }

  // ---- 8. save format 9
  { static A a; Setup(a, 1); jf::Engine &e = a.engine;
    e.mod[2].src = (uint8_t)LaneSrc(4); e.mod[6].src = jf::SourceCode(1, 6);
    a.play_grp_mask[0] = 0x05; a.play_grp_mask[1] = 0x30; a.scope_tick = true;
    uint8_t b[1024]; memset(b, 0, sizeof b); util::StreamBufferWriter w(b, sizeof b); const size_t n = a.SaveAppData(w);
    CHECK(n == 953 && n == a.appdata_storage_size() && b[0] == 10, "953 bytes, format 10 (v8.3)");
    static A r; r.Init(); util::StreamBufferReader rd(b, n); CHECK(r.RestoreAppData(rd) == 953, "reads 953");
    CHECK(r.engine.mod[2].src == LaneSrc(4) && jf::SourceIndex(r.engine.mod[6], 6) == 1 && r.engine.mod[0].src == 0, "sources back");
    CHECK(r.play_grp_mask[0] == 0x05 && r.play_grp_mask[1] == 0x30 && r.scope_tick, "groups and the now mark back");
    // format 8 (the first 397 bytes, version 8): every input on its own jack, no groups, now line
    uint8_t o[1024]; memcpy(o, b, 397); o[0] = 8;
    static A r8; r8.Init(); r8.play_grp_mask[0] = 3; r8.scope_tick = true; r8.engine.mod[2].src = 9;
    util::StreamBufferReader r8d(o, 397);
    CHECK(r8.RestoreAppData(r8d) == 397 && r8.engine.mod[2].src == 0 && !r8.play_grp_mask[0] && !r8.scope_tick && r8.engine.mod[2].target == e.mod[2].target, "format 8 loads");
    // bad bytes: a source past L8 = own jack, a lane in both groups stays in G1
    b[397 + 2] = 77; b[397 + 3] = 4; b[405] = 0x0F; b[406] = 0x3C;
    static A rb; rb.Init(); util::StreamBufferReader rbd(b, n); rb.RestoreAppData(rbd);
    CHECK(rb.engine.mod[2].src == 0 && rb.engine.mod[3].src == 0, "bad source = own jack (code 4 on input 4 is its own jack)");
    CHECK(rb.play_grp_mask[0] == 0x0F && rb.play_grp_mask[1] == 0x30, "a lane in one group at most (%x %x)", rb.play_grp_mask[0], rb.play_grp_mask[1]);
    // a load is not undone by Y
    static A ry; Setup(ry, 0); ry.page = A::PAGE_CV; HoldR(ry); ry.rec_cursor = A::R_DUCK; Btn(ry, OC::CONTROL_BUTTON_R);
    util::StreamBufferReader ryd(b, n); ry.RestoreAppData(ryd); const jf::LaneSettings after = ry.engine.lane[7];
    Btn(ry, OC::CONTROL_BUTTON_Y); CHECK(!memcmp(&after, &ry.engine.lane[7], sizeof after), "Y after a load changes nothing");
    a.page = A::PAGE_GLOBAL; Draw(a); CHECK(Has("v" JF_APP_VERSION), "GLOBAL shows the version"); }

  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails ? 1 : 0;
}
