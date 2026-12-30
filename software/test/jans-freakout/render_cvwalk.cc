// v8.2 CV lane patching walk-through screens, from the real code (w*.pgm).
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
static void HoldR(A &a) { Ev(a, UI::EVENT_BUTTON_DOWN, OC::CONTROL_BUTTON_R); Ev(a, UI::EVENT_BUTTON_LONG_PRESS, OC::CONTROL_BUTTON_R); Ev(a, UI::EVENT_BUTTON_LONG_RELEASE, OC::CONTROL_BUTTON_R); }
static void Save(A &a, const char *name) {
  screen().clear(); a.DrawMenu();
  printf("== %s\n", name); for (auto &r : screen().text) { std::string s = r; while (!s.empty() && s.back()==' ') s.pop_back(); if (!s.empty()) printf("  |%s\n", s.c_str()); }
  FILE *f = fopen(name, "wb"); fprintf(f, "P5 128 64 255\n");
  for (int y = 0; y < 64; ++y) for (int x = 0; x < 128; ++x) fputc(screen().px[y][x] == '#' ? 255 : 0, f);
  fclose(f);
}
int main() {
  static A a; a.Init(); a.engine.LoadKit(0); a.ApplyScales(); a.engine.ResetPosition(); a.engine.running = true;
  printf("bpm10 %d lane4 prob %d type5 %d\n", a.engine.bpm10, a.engine.lane[3].prob, a.engine.lane[4].type);
  a.page = A::PAGE_CV; a.cv_sel = 0; a.cv_cursor = 0; Run(a, 3000); Save(a, "w1_cv_input1.pgm");
  Btn(a, OC::CONTROL_BUTTON_R); for (int i = 0; i < 12; ++i) Enc(a, false, 1); Run(a, 500); Save(a, "w2_sr_l5_edit.pgm");
  Btn(a, OC::CONTROL_BUTTON_R);
  Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R); for (int i = 0; i < 4; ++i) Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R);   // TG L4
  Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R); for (int i = 0; i < 2; ++i) Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R);   // PM PB
  Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R); for (int i = 0; i < 15; ++i) Enc(a, false, -1); Btn(a, OC::CONTROL_BUTTON_R); // AT 25
  printf("slot0 src %d tg %d pm %d at %d cursor %d\n", a.engine.mod[0].src, a.engine.mod[0].target, a.engine.mod[0].param, a.engine.mod[0].atten, a.cv_cursor);
  Run(a, 6000); Save(a, "w3_patched_a.pgm"); Run(a, 9000); Save(a, "w4_patched_b.pgm");
  a.engine.lane[4].mute = 1; Run(a, 4000); Save(a, "w5_muted.pgm"); a.engine.lane[4].mute = 0; Run(a, 2000);
  a.page = A::PAGE_LANE; a.lane_page = A::LP_MOD; a.lane_sel = 3; a.mod_cursor = 0; Run(a, 100); Save(a, "w6_mod_page.pgm");
  a.page = A::PAGE_PLAY; a.play_set = A::PS_PROB; a.play_all = false; a.play_grp = 0; a.lane_sel = 3; a.play_adj = false; Run(a, 3000); Save(a, "w7_play.pgm");
  a.page = A::PAGE_CV; a.cv_sel = 2; a.cv_cursor = 0; HoldR(a); Save(a, "w8_recipes.pgm");
  a.rec_cursor = A::R_BREATHE; Btn(a, OC::CONTROL_BUTTON_R); Run(a, 3000); Save(a, "w9_breathe.pgm");
  return 0;
}
