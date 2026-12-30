// v8.1: Range on PLAY (pitch lanes, 0-24, randomise 0-14), the Focus macro (pitch lanes: Range
// toward 0, Bias toward 100, Octave jump toward 0), and CV on the four macros (EN CH SP FO): CV
// pushes the played settings (eff) toward the macro's aims, the knob settings (lane) never move.
// g++ -std=c++17 -Istub -I.. v81_test.cc -o v81_test && ./v81_test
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
static bool Has(const char *t) { for (auto &r : screen().text) if (r.find(t) != std::string::npos) return true; return false; }
static void Draw(A &a) { screen().clear(); screen().bad_chars = 0; a.DrawMenu(); }
static void Settle(jf::Engine &e, int ticks = 4000) { for (int t = 0; t < ticks; ++t) e.Tick(); }
// ACID kit: 1 GATE 3PO leader, 2 PITCH follows 1, 3-4 TRIG Euclid, 5-8 CV
static void Setup(A &a) { a.Init(); a.engine.LoadKit(1); a.ApplyScales(); a.engine.ResetPosition(); a.page = A::PAGE_PLAY; }
static void ToLane(A &a, int l) { a.play_all = false; a.play_grp = 0; a.lane_sel = (int8_t)l; }
static int Val(A &a, int ps, int t) { int mx; return a.PlayValue(ps, t, mx); }
static void Patch(jf::Engine &e, int in, int target, int param, int atten = 20, int offset = 0) {
  e.mod[in].target = (uint8_t)target; e.mod[in].param = (uint8_t)param; e.mod[in].atten = (int8_t)atten; e.mod[in].offset = (int8_t)offset;
}

int main() {
  // ---- 1. Range on PLAY
  { static A a; Setup(a);
    CHECK(!strcmp(A::PlayName(A::PS_RANGE), "Range") && A::PS_RANGE == A::PS_TIE + 1 && A::PS_SLIDE == A::PS_RANGE + 1, "Range sits between Tie and Slide");
    CHECK(a.PlayTarget(A::PS_RANGE, 1) == 1, "pitch lane 2 uses Range (its own, not its leader's)");
    for (int l = 0; l < 8; ++l) if (l != 1) CHECK(a.PlayTarget(A::PS_RANGE, l) < 0, "lane %d is not pitch: no Range", l + 1);
    a.play_set = A::PS_RANGE; ToLane(a, 1); a.play_adj = true;
    a.engine.lane[1].range = 7;
    Enc(a, false, 1); CHECK(a.engine.lane[1].range == 8, "turn up: 8");
    for (int i = 0; i < 40; ++i) Enc(a, false, 1);
    CHECK(a.engine.lane[1].range == 24, "held at 24 (%d)", a.engine.lane[1].range);
    int mx = 0; CHECK(a.PlayValue(A::PS_RANGE, 1, mx) == 24 && mx == 24, "bar scale 0-24");
    Draw(a); CHECK(Has("Range") && Has("24") && !Has("24%") && screen().bad_chars == 0, "shows the plain number");
    for (int i = 0; i < 40; ++i) Enc(a, false, -1);
    CHECK(a.engine.lane[1].range == 0, "held at 0 (root only)");
    // randomise: 0-14, never the same value twice in a row on one lane
    a.engine.lane[1].range = 7; bool over = false, moved = true; int seen = 0;
    for (int i = 0; i < 300; ++i) {
      const int before = a.engine.lane[1].range;
      Btn(a, OC::CONTROL_BUTTON_L);
      const int r = a.engine.lane[1].range;
      over |= r > 14; moved &= r != before; seen |= 1 << r;
    }
    CHECK(!over, "left press stays inside 0-14");
    CHECK(moved, "left press always changes the value on one lane");
    CHECK(seen == 0x7FFF, "every value 0-14 comes up (mask %x)", seen);
    // short Y: 0, and again: back
    a.engine.lane[1].range = 9;
    Btn(a, OC::CONTROL_BUTTON_Y); CHECK(a.engine.lane[1].range == 0, "short Y: Range 0");
    Btn(a, OC::CONTROL_BUTTON_Y); CHECK(a.engine.lane[1].range == 9, "short Y again: back to 9 (%d)", a.engine.lane[1].range);
    // ALL: only the pitch lane moves
    uint8_t r0[8]; for (int l = 0; l < 8; ++l) r0[l] = a.engine.lane[l].range;
    a.play_all = true; Enc(a, false, 3);
    for (int l = 0; l < 8; ++l) CHECK(a.engine.lane[l].range == (l == 1 ? 12 : r0[l]), "ALL +3: lane %d range %d", l + 1, a.engine.lane[l].range);
  }

  // ---- 2. Focus on the knob
  { static A a; Setup(a);
    CHECK(!strcmp(A::PlayName(A::PS_FOCUS), "Focus") && A::PS_FOCUS == A::PS_SPACE + 1 && A::PS_FOCUS - A::PS_ENERGY == jf::MC_FOCUS, "Focus is the 4th macro, after Space");
    CHECK(A::IsMacro(A::PS_FOCUS) && !A::IsMacro(A::PS_XDROP) && !A::IsMacro(A::PS_RANGE), "IsMacro");
    for (int l = 0; l < 8; ++l) CHECK((a.PlayTarget(A::PS_FOCUS, l) >= 0) == (l == 1), "Focus on pitch lanes only (lane %d)", l + 1);
    jf::LaneSettings &L = a.engine.lane[1];
    L.range = 10; L.bias = 20; L.octj = 40;
    a.play_set = A::PS_FOCUS; ToLane(a, 1); a.play_adj = true;
    for (int i = 0; i < 10; ++i) Enc(a, false, 1);          // 10 clicks = 50 %
    CHECK(Val(a, A::PS_FOCUS, 1) == 50, "50 %% (%d)", Val(a, A::PS_FOCUS, 1));
    CHECK(L.range == 5 && L.bias == 60 && L.octj == 20, "50 %%: range %d bias %d octj %d (wanted 5 60 20)", L.range, L.bias, L.octj);
    for (int i = 0; i < 20; ++i) Enc(a, false, 1);
    CHECK(L.range == 0 && L.bias == 100 && L.octj == 0, "100 %%: range %d bias %d octj %d", L.range, L.bias, L.octj);
    for (int i = 0; i < 30; ++i) Enc(a, false, -1);
    CHECK(L.range == 10 && L.bias == 20 && L.octj == 40, "back to 0 %%: the base exactly (%d %d %d)", L.range, L.bias, L.octj);
    // short Y: Focus back to 0, again: back
    for (int i = 0; i < 8; ++i) Enc(a, false, 1);
    Btn(a, OC::CONTROL_BUTTON_Y); CHECK(Val(a, A::PS_FOCUS, 1) == 0 && L.range == 10, "short Y: Focus off");
    Btn(a, OC::CONTROL_BUTTON_Y); CHECK(Val(a, A::PS_FOCUS, 1) == 40 && L.range == 6, "short Y again: 40 %% (%d, range %d)", Val(a, A::PS_FOCUS, 1), L.range);
    // Chaos also moves Octave jump: editing it there makes Focus read 0 (the shared rule)
    a.play_set = A::PS_OCTJ; Enc(a, false, 1);
    CHECK(Val(a, A::PS_FOCUS, 1) == 0, "editing Octave jump drops the Focus amount to 0");
    // randomise 0-100 in 5 % steps
    a.play_set = A::PS_FOCUS; bool bad = false;
    for (int i = 0; i < 100; ++i) { Btn(a, OC::CONTROL_BUTTON_L); const int v = Val(a, A::PS_FOCUS, 1); bad |= v < 0 || v > 100 || v % 5; }
    CHECK(!bad, "Focus randomises 0-100 in 5 %% steps");
  }

  // ---- 3. CV on Focus (engine): the played copy moves, the knob copy does not
  { static A a; Setup(a); jf::Engine &e = a.engine;
    CHECK(jf::JM_COUNT == 23 && jf::JM_FOCUS == 22 && jf::JM_MACRO0 + jf::MC_FOCUS == jf::JM_FOCUS, "four macro CV settings at the end (v8.3: DR before them)");
    CHECK(!strcmp(jf::kModInfo[jf::JM_ENERGY].name, "EN") && !strcmp(jf::kModInfo[jf::JM_CHAOS].name, "CH")
          && !strcmp(jf::kModInfo[jf::JM_SPACE].name, "SP") && !strcmp(jf::kModInfo[jf::JM_FOCUS].name, "FO"), "names EN CH SP FO");
    e.lane[1].range = 10; e.lane[1].bias = 20; e.lane[1].octj = 40;
    Patch(e, 0, 2, jf::JM_FOCUS);
    e.cv_in[0] = 5 * kV; Settle(e);
    CHECK(e.eff[1].range == 0 && e.eff[1].bias == 100 && e.eff[1].octj == 0, "+5 V: eff %d %d %d (wanted 0 100 0)", e.eff[1].range, e.eff[1].bias, e.eff[1].octj);
    CHECK(e.lane[1].range == 10 && e.lane[1].bias == 20 && e.lane[1].octj == 40, "the knob settings are untouched");
    CHECK(e.cv_macro[1][jf::MC_FOCUS] == 100 && e.LiveValue(1, jf::JM_FOCUS) == 100 && e.KnobValue(1, jf::JM_FOCUS) == 0, "amount 100, knob 0");
    CHECK((e.modded[1] >> jf::JM_FOCUS) & 1, "marked as moved by CV");
    e.cv_in[0] = (int)(2.5 * kV); Settle(e);
    CHECK(abs(e.cv_macro[1][jf::MC_FOCUS] - 50) <= 1, "+2.5 V: about 50 %% (%d)", e.cv_macro[1][jf::MC_FOCUS]);
    CHECK(e.eff[1].range == 5 && e.eff[1].bias == 60 && e.eff[1].octj == 20, "+2.5 V: eff %d %d %d", e.eff[1].range, e.eff[1].bias, e.eff[1].octj);
    e.cv_in[0] = -5 * kV; Settle(e);
    CHECK(e.cv_macro[1][jf::MC_FOCUS] == 0 && e.eff[1].range == 10 && e.eff[1].bias == 20 && e.eff[1].octj == 40, "-5 V: nothing (no negative side)");
    e.cv_in[0] = 0; Settle(e);
    CHECK(e.eff[1].range == 10, "0 V: the knob settings play");
    // Focus on a lane that is not pitch does nothing
    Patch(e, 0, 1, jf::JM_FOCUS); e.cv_in[0] = 5 * kV; Settle(e);
    CHECK(e.eff[0].range == e.lane[0].range && e.eff[0].octj == e.lane[0].octj && e.eff[0].bias == e.lane[0].bias, "Focus on the gate lane: no change");
    // the offset gives an amount with nothing patched
    Patch(e, 0, 2, jf::JM_FOCUS, 20, 10); e.cv_in[0] = 0; Settle(e);
    CHECK(abs(e.cv_macro[1][jf::MC_FOCUS] - 50) <= 1, "offset +50 %%: amount %d", e.cv_macro[1][jf::MC_FOCUS]);
    // CV adds to the knob macro: knob Focus 50 % then CV 100 % = fully focused, knob copy at 50 %
    Patch(e, 0, 2, jf::JM_FOCUS); e.cv_in[0] = 0; Settle(e);
    a.play_set = A::PS_FOCUS; ToLane(a, 1); a.play_adj = true;
    for (int i = 0; i < 10; ++i) Enc(a, false, 1);
    e.cv_in[0] = 5 * kV; Settle(e);
    CHECK(e.lane[1].range == 5 && e.eff[1].range == 0 && Val(a, A::PS_FOCUS, 1) == 50, "knob 50 %% + CV 100 %%: knob range %d, played %d", e.lane[1].range, e.eff[1].range);
    // PLAY marks the value with * while CV moves it
    Draw(a); CHECK(Has("*50>100%") && screen().bad_chars == 0, "PLAY shows *50>100%% (knob > played, v8.2)");
    e.cv_in[0] = 0; Patch(e, 0, 0, jf::JM_FOCUS); Settle(e);
    Draw(a); CHECK(Has("50%") && !Has("*50%"), "no * once the input is off");
  }

  // ---- 4. CV on Energy, Chaos, Space
  { static A a; Setup(a); jf::Engine &e = a.engine;
    jf::LaneSettings &g = e.lane[0];                           // GATE 3PO leader
    g.density = 3; g.prob = 60; g.tie = 10; g.drift = 0; g.loop = 0;
    Patch(e, 0, 1, jf::JM_ENERGY); e.cv_in[0] = 5 * kV; Settle(e);
    CHECK(e.eff[0].density == 7 && e.eff[0].prob == 100 && e.eff[0].tie == 50, "Energy +5 V: %d %d %d", e.eff[0].density, e.eff[0].prob, e.eff[0].tie);
    CHECK(g.density == 3 && g.prob == 60 && g.tie == 10, "Energy: knob settings untouched");
    Patch(e, 0, 1, jf::JM_CHAOS); Settle(e);
    CHECK(e.eff[0].drift == 100 && e.eff[0].density == 3, "Chaos +5 V: drift %d, density back to the knob", e.eff[0].drift);
    Patch(e, 0, 1, jf::JM_SPACE); Settle(e);
    CHECK(e.eff[0].prob == 0 && e.eff[0].loop == 4, "Space +5 V: prob %d loop %d", e.eff[0].prob, e.eff[0].loop);
    e.cv_in[0] = (int)(0.06 * kV); Settle(e);                  // about 1 %: Loop OFF becomes the pattern length
    const int len = g.steps ? g.steps : 16;
    CHECK(e.cv_macro[0][jf::MC_SPACE] >= 1 && e.eff[0].loop == len, "Space 1 %%: loop %d (wanted %d)", e.eff[0].loop, len);
    e.cv_in[0] = 0; Settle(e);
    CHECK(e.eff[0].loop == 0 && g.loop == 0, "Space 0: Loop OFF again");
    // two macros on one lane: Energy then Space, in that order, from the played values
    Patch(e, 0, 1, jf::JM_ENERGY); Patch(e, 1, 1, jf::JM_SPACE); e.cv_in[0] = 5 * kV; e.cv_in[1] = (int)(2.5 * kV); Settle(e);
    CHECK(e.eff[0].prob == 50, "Energy 100 %% then Space 50 %%: prob %d (wanted 50)", e.eff[0].prob);
    // ALL lanes: every lane gets its own amount
    Patch(e, 1, 0, jf::JM_SPACE); Patch(e, 0, jf::kModTargetAll, jf::JM_ENERGY); Settle(e);
    for (int l = 0; l < 8; ++l) CHECK(e.cv_macro[l][jf::MC_ENERGY] == 100 && e.eff[l].prob == 100, "ALL: lane %d prob %d", l + 1, e.eff[l].prob);
    e.cv_in[0] = 0; e.cv_in[1] = 0; Patch(e, 0, 0, jf::JM_ENERGY); Settle(e);
    for (int l = 0; l < 8; ++l) CHECK(e.cv_macro[l][jf::MC_ENERGY] == 0, "input off: lane %d amount 0", l + 1);
  }

  // ---- 5. Space under a moving CV: the loop changes live and the lanes keep playing
  { static A a; Setup(a); jf::Engine &e = a.engine;
    e.running = true; e.lane[0].loop = 0;
    Patch(e, 0, 1, jf::JM_SPACE);
    uint32_t seed = 1; bool bad = false; int loops = 0, last = -1, gates = 0;
    for (int t = 0; t < 400000; ++t) {
      seed = seed * 1664525u + 1013904223u;
      const double ramp = 2.5 + 2.5 * sin(t * 2e-5);            // a slow LFO, 0..5 V
      e.cv_in[0] = (int)(ramp * kV) + (int)(seed >> 24) - 128;  // plus ADC-like noise
      e.Tick();
      const int lp = e.eff[0].loop;
      if (lp != last) { ++loops; last = lp; }
      bad |= lp > 32 || e.st[0].step_pos >= 32;
      gates += e.st[0].active ? 1 : 0;
    }
    CHECK(!bad, "loop and step position stay in range");
    CHECK(loops > 5 && loops < 2000, "the loop moves with the CV but does not chatter (%d changes)", loops);
    CHECK(e.lane[0].loop == 0, "the knob Loop stays OFF");
    e.cv_in[0] = 0; for (int t = 0; t < 4000; ++t) e.Tick();
    CHECK(e.eff[0].loop == 0, "CV gone: Loop OFF");
    (void)gates;
  }

  // ---- 6. CV page and MOD page show the macros
  { static A a; Setup(a); jf::Engine &e = a.engine;
    Patch(e, 0, 2, jf::JM_FOCUS); e.cv_in[0] = 5 * kV; Settle(e);
    a.page = A::PAGE_CV; a.cv_sel = 0; Draw(a);
    CHECK(Has("FO") && Has("+100%") && screen().bad_chars == 0, "CV page: L2 FO +100%%");
    a.page = A::PAGE_LANE; a.lane_page = A::LP_MOD; a.lane_sel = 1; Draw(a);
    CHECK(Has("FO") && screen().bad_chars == 0, "MOD page lists FO");
    // the CV page's PM field reaches all four and stops at FO
    a.page = A::PAGE_CV; a.cv_sel = 3; e.mod[3].param = jf::JM_DECAY;
    for (int i = 0; i < 10; ++i) a.EditCv(A::C_PARAM, 1);
    CHECK(e.mod[3].param == jf::JM_FOCUS, "PM stops at FO (%d)", e.mod[3].param);
  }

  // ---- 7. save: a macro patch survives a save and restore, save size unchanged
  { static A a; Setup(a);
    Patch(a.engine, 4, 2, jf::JM_FOCUS, -12, 4);
    uint8_t b[1024]; memset(b, 0, sizeof b); util::StreamBufferWriter w(b, sizeof b); const size_t n = a.SaveAppData(w);
    static A c; c.Init(); util::StreamBufferReader r(b, n); c.RestoreAppData(r);
    const jf::ModSlot &m = c.engine.mod[4];
    CHECK(m.target == 2 && m.param == jf::JM_FOCUS && m.atten == -12 && m.offset == 4, "restored %d %d %d %d", m.target, m.param, m.atten, m.offset);
    CHECK(n == 953, "save size %zu (wanted 953, format unchanged)", n);
  }

  if (fails) { printf("FAILED (%d)\n", fails); return 1; }
  printf("ALL PASS\n");
  return 0;
}
