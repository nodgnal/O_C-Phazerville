// Renders the real app screens to PGM files (128x64), for a look without the module.
// g++ -std=c++17 -Istub -I.. render_screens.cc -o render_screens && ./render_screens
#include "HSApplication.h"
#define private public
#include "JansFreakout.h"
#undef private
static void Enc(AppJansFreakout &a, bool left, int v) { UI::Event e{UI::EVENT_ENCODER, (uint16_t)(left ? OC::CONTROL_ENCODER_L : OC::CONTROL_ENCODER_R), v}; a.HandleEncoderEvent(e); }
static void Btn(AppJansFreakout &a, int c) { UI::Event d{UI::EVENT_BUTTON_DOWN, (uint16_t)c, 0}, e{UI::EVENT_BUTTON_PRESS, (uint16_t)c, 0}; a.HandleButtonEvent(d); a.HandleButtonEvent(e); }
static void Btn(AppJansFreakout &a, int c);
static void GoTo(AppJansFreakout &a, int param) {       // the lane page that holds `param`, then the cursor onto it
  int8_t list[AppJansFreakout::P_COUNT]; int n = 0, lp = -1;
  for (int p = 0; p < 2 && lp < 0; ++p) { n = a.BuildList(a.lane_sel, list, p); for (int k = 0; k < n; ++k) if (list[k] == param) lp = p; }
  for (int i = 0; i < 3 && lp >= 0 && a.lane_page != lp; ++i) Btn(a, OC::CONTROL_BUTTON_A);
  n = a.BuildList(a.lane_sel, list);
  int want = -1; for (int k = 0; k < n; ++k) if (list[k] == param) want = k;
  for (int i = 0; i < 40 && want >= 0 && a.cursor != want; ++i) Enc(a, false, want > a.cursor ? 1 : -1);
}
static void Run(AppJansFreakout &a, int ticks) { OC::IOFrame f; for (int t = 0; t < ticks; ++t) a.Process(&f); }
static void Save(AppJansFreakout &a, const char *name) {
  screen().clear(); a.DrawMenu();
  FILE *f = fopen(name, "wb"); fprintf(f, "P5 128 64 255\n");
  for (int y = 0; y < 64; ++y) for (int x = 0; x < 128; ++x) fputc(screen().px[y][x] == '#' ? 255 : 0, f);
  fclose(f);
}
static void LoadAcid(AppJansFreakout &a) {
  Btn(a, OC::CONTROL_BUTTON_DOWN); Btn(a, OC::CONTROL_BUTTON_DOWN); Btn(a, OC::CONTROL_BUTTON_DOWN);   // PLAY, CV, GLOBAL
  for (int i = 0; i < 3; ++i) Enc(a, true, 1);
  Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R);
  Enc(a, true, 1); Btn(a, OC::CONTROL_BUTTON_R);
  Btn(a, OC::CONTROL_BUTTON_DOWN);
}
int main() {
  { static AppJansFreakout a; a.Init(); Run(a, 9000); Save(a, "s1_drums_lane1.pgm"); }
  { static AppJansFreakout a; a.Init(); LoadAcid(a); Run(a, 7000); Save(a, "s2_acid_gate.pgm"); }
  { static AppJansFreakout a; a.Init(); LoadAcid(a); Enc(a, true, 1); Run(a, 11000);
    GoTo(a, AppJansFreakout::P_BIAS); Save(a, "s3_acid_pitch.pgm"); }
  { static AppJansFreakout a; a.Init(); LoadAcid(a); Run(a, 5000);
    GoTo(a, AppJansFreakout::P_DRIFT); Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, 20); Btn(a, OC::CONTROL_BUTTON_R);
    GoTo(a, AppJansFreakout::P_BANK); Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R);
    a.engine.mod[0].target = 1; a.engine.mod[0].param = jf::JM_SEED; a.engine.mod[0].offset = 8;  // SD moved by CV
    Run(a, 200); GoTo(a, AppJansFreakout::P_BANK); Save(a, "s4_drift_bank.pgm"); }
  { static AppJansFreakout a; a.Init(); LoadAcid(a);
    HS::mock_cv[0] = 3 * 1536; HS::mock_cv[1] = -2 * 1536; HS::mock_cv[2] = (int)(1.2 * 1536); HS::mock_cv[5] = 5 * 1536;
    a.engine.mod[0] = {1, jf::JM_DENSITY, 20, 0};
    a.engine.mod[1] = {2, jf::JM_BIAS, -20, 10};
    a.engine.mod[2] = {jf::kModTargetAll, jf::JM_BANK, 20, 0};
    a.engine.mod[5] = {2, jf::JM_REPEAT, 10, 4};
    Btn(a, OC::CONTROL_BUTTON_DOWN); Btn(a, OC::CONTROL_BUTTON_DOWN); Enc(a, true, 1); Run(a, 3000); Save(a, "s5_cv_page.pgm"); }
  { static AppJansFreakout a; a.Init(); LoadAcid(a); Btn(a, OC::CONTROL_BUTTON_DOWN); Btn(a, OC::CONTROL_BUTTON_DOWN); Btn(a, OC::CONTROL_BUTTON_DOWN);
    for (int i = 0; i < 6; ++i) Enc(a, true, 1); Run(a, 3000); a.ToggleRun(); Run(a, 10); Save(a, "s6_global.pgm"); }
  return 0;
}
