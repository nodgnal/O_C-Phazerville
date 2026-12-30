// v8.2 walk-through on the ACID kit: lane 3 as a moving kick, Focus on the 3PO pitch lane (a*.pgm).
#include "HSApplication.h"
#define private public
#include "JansFreakout.h"
#undef private
#include <string>
typedef AppJansFreakout A;
static void Run(A &a, int t) { OC::IOFrame f; for (int i = 0; i < t; ++i) a.Process(&f); }
static void Enc(A &a, bool left, int v) { UI::Event e{UI::EVENT_ENCODER, (uint16_t)(left ? OC::CONTROL_ENCODER_L : OC::CONTROL_ENCODER_R), v}; a.HandleEncoderEvent(e); }
static void Ev(A &a, UI::EventType t, int c) { UI::Event e{t, (uint16_t)c, 0}; a.HandleButtonEvent(e); }
static void Btn(A &a, int c) { Ev(a, UI::EVENT_BUTTON_DOWN, c); Ev(a, UI::EVENT_BUTTON_PRESS, c); }
static void R(A &a, int n) { for (int i = 0; i < abs(n); ++i) Enc(a, false, n > 0 ? 1 : -1); }
static void L(A &a, int n) { for (int i = 0; i < abs(n); ++i) Enc(a, true, n > 0 ? 1 : -1); }
static void Field(A &a, int clicks) { Btn(a, OC::CONTROL_BUTTON_R); R(a, clicks); Btn(a, OC::CONTROL_BUTTON_R); }
static void Save(A &a, const char *name) {
  screen().clear(); a.DrawMenu();
  printf("== %s\n", name); for (auto &r : screen().text) { std::string s = r; while (!s.empty() && s.back()==' ') s.pop_back(); if (!s.empty()) printf("  |%s\n", s.c_str()); }
  FILE *f = fopen(name, "wb"); fprintf(f, "P5 128 64 255\n");
  for (int y = 0; y < 64; ++y) for (int x = 0; x < 128; ++x) fputc(screen().px[y][x] == '#' ? 255 : 0, f);
  fclose(f);
}
int main() {
  static A a; a.Init();
  // GLOBAL: KIT -> ACID, LOAD
  a.page = A::PAGE_GLOBAL; a.gcursor = A::G_KIT; a.kit_sel = 1; Btn(a, OC::CONTROL_BUTTON_R); Btn(a, OC::CONTROL_BUTTON_R);
  a.engine.running = true; Run(a, 4000); a.gcursor = A::G_KIT; Save(a, "a01_global_acid.pgm");
  // lane 3 PATTERN: EU BKBEAT -> 4FLOOR
  a.page = A::PAGE_LANE; a.lane_page = A::LP_PATTERN; a.lane_sel = 2;
  { int8_t l[A::P_COUNT]; int n = a.BuildList(2, l); for (int k = 0; k < n; ++k) if (l[k] == A::P_EUCLID) a.cursor = (int8_t)k; }
  Run(a, 200); Save(a, "a02_lane3_bkbeat.pgm");
  Field(a, -2); Run(a, 4000); Save(a, "a03_lane3_4floor.pgm");
  printf("lane3 preset %d steps %d pulses %d\n", a.engine.lane[2].preset, a.engine.lane[2].steps, a.engine.lane[2].pulses);
  // CV input 1: SR L6, TG L3, PM PL, AT 10 %
  a.page = A::PAGE_CV; a.cv_sel = 0; a.cv_cursor = 0;
  Field(a, 13); R(a, 1); Field(a, 3); R(a, 1); Field(a, 9); R(a, 1); Field(a, -18);
  printf("in1 src %d tg %d pm %d at %d\n", a.engine.mod[0].src, a.engine.mod[0].target, a.engine.mod[0].param, a.engine.mod[0].atten);
  int lo = 99, hi = -1; for (int t = 0; t < 140000; ++t) { Run(a, 1); int v = a.engine.eff[2].pulses; lo = v < lo ? v : lo; hi = v > hi ? v : hi; }
  printf("lane3 played pulses %d..%d over 2 bars\n", lo, hi);
  Save(a, "a04_in1_kick.pgm");
  for (int t = 0; t < 140000 && a.engine.eff[2].pulses != hi; ++t) Run(a, 1); Save(a, "a05_in1_kick_busy.pgm");
  a.page = A::PAGE_LANE; a.lane_page = A::LP_PATTERN; a.lane_sel = 2; Save(a, "a06_lane3_busy.pgm");
  for (int t = 0; t < 140000 && a.engine.eff[2].pulses != lo; ++t) Run(a, 1); Save(a, "a07_lane3_sparse.pgm");
  // CV input 2: SR L5, TG L2, PM FO, AT 25 %, OS 50 %
  a.page = A::PAGE_CV; L(a, 1); a.cv_cursor = 0;
  Field(a, 11); R(a, 1); Field(a, 2); R(a, 1); Field(a, 21); R(a, 1); Field(a, -15); R(a, 1); Field(a, 10);
  printf("in2 sel %d src %d tg %d pm %d at %d os %d\n", a.cv_sel, a.engine.mod[1].src, a.engine.mod[1].target, a.engine.mod[1].param, a.engine.mod[1].atten, a.engine.mod[1].offset);
  int flo = 999, fhi = -1; for (int t = 0; t < 70000; ++t) { Run(a, 1); int v = a.engine.cv_macro[1][jf::MC_FOCUS]; flo = v < flo ? v : flo; fhi = v > fhi ? v : fhi; }
  printf("focus on lane 2: %d..%d over a bar\n", flo, fhi);
  for (int t = 0; t < 70000 && a.engine.cv_macro[1][jf::MC_FOCUS] < fhi; ++t) Run(a, 1); Save(a, "a08_in2_focus_full.pgm");
  a.page = A::PAGE_LANE; a.lane_page = A::LP_SOUND; a.lane_sel = 1; a.cursor = 0; Save(a, "a09_lane2_root.pgm");
  for (int t = 0; t < 70000 && a.engine.cv_macro[1][jf::MC_FOCUS] > flo; ++t) Run(a, 1); Save(a, "a10_lane2_open.pgm");
  a.page = A::PAGE_PLAY; a.play_set = A::PS_FOCUS; a.lane_sel = 1; a.play_adj = false; a.play_all = false; a.play_grp = 0;
  for (int t = 0; t < 30000 && a.engine.cv_macro[1][jf::MC_FOCUS] < 60; ++t) Run(a, 1); Save(a, "a11_play_focus.pgm");
  a.page = A::PAGE_LANE; a.lane_page = A::LP_MOD; a.lane_sel = 1; a.mod_cursor = 1 * A::MF_COUNT; Save(a, "a12_mod_lane2.pgm");
  return 0;
}
