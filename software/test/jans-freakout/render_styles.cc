// Renders the pattern view in each lane type's style (v6.2) to PGM files.
// g++ -std=c++17 -Istub -I.. render_styles.cc -o render_styles && ./render_styles
#include "HSApplication.h"
#define private public
#include "JansFreakout.h"
#undef private
static void Enc(AppJansFreakout &a, bool left, int v) { UI::Event e{UI::EVENT_ENCODER, (uint16_t)(left ? OC::CONTROL_ENCODER_L : OC::CONTROL_ENCODER_R), v}; a.HandleEncoderEvent(e); }
static void Btn(AppJansFreakout &a, int c) { UI::Event e{UI::EVENT_BUTTON_PRESS, (uint16_t)c, 0}; a.HandleButtonEvent(e); }
static void Run(AppJansFreakout &a, int t) { OC::IOFrame f; for (int i = 0; i < t; ++i) a.Process(&f); }
static void Save(AppJansFreakout &a, const char *name) {
  screen().clear(); a.DrawMenu();
  FILE *f = fopen(name, "wb"); fprintf(f, "P5 128 64 255\n");
  for (int y = 0; y < 64; ++y) for (int x = 0; x < 128; ++x) fputc(screen().px[y][x] == '#' ? 255 : 0, f);
  fclose(f);
}
static void LoadAcid(AppJansFreakout &a) {
  Btn(a, OC::CONTROL_BUTTON_DOWN); Btn(a, OC::CONTROL_BUTTON_DOWN); Btn(a, OC::CONTROL_BUTTON_DOWN);
  for (int i = 0; i < 3; ++i) Enc(a, true, 1);
  Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R);
  Enc(a, true, 1); Btn(a, OC::CONTROL_BUTTON_R);
  Btn(a, OC::CONTROL_BUTTON_DOWN);
}
int main() {
  { static AppJansFreakout a; a.Init(); Run(a, 9000); Save(a, "s1.pgm"); }                       // TRIG kick 4FLOOR
  { static AppJansFreakout a; a.Init(); jf::LaneSettings &l = a.engine.lane[2];                  // TRIG 3PO with accents, ties
    l.src = jf::SRC_3PO; l.steps = 16; l.rot = 0; l.density = 3; l.accent = 60; l.tie = 40; a.engine.ResetPosition();
    Enc(a, true, 1); Enc(a, true, 1); Run(a, 6000); Save(a, "s2.pgm"); }
  { static AppJansFreakout a; a.Init(); LoadAcid(a); Run(a, 7000); Save(a, "s3.pgm"); }          // GATE acid lane 1
  { static AppJansFreakout a; a.Init(); LoadAcid(a); Enc(a, true, 1); Run(a, 7000); Save(a, "s4.pgm"); }   // PITCH acid lane 2
  { static AppJansFreakout a; a.Init(); LoadAcid(a); jf::LaneSettings &p = a.engine.lane[1];     // PITCH, wide range, more jumps
    p.range = 14; p.octj = 40; p.bias = 0; p.repeat = 0; a.engine.lane[0].density = 6; a.engine.ResetPosition();
    Enc(a, true, 1); Run(a, 7000); Save(a, "s5.pgm"); }
  { static AppJansFreakout a; a.Init(); jf::LaneSettings &l = a.engine.lane[2];                  // TRIG 3PO, 32 steps
    l.src = jf::SRC_3PO; l.steps = 32; l.rot = 0; l.density = 4; l.accent = 50; l.tie = 30; a.engine.ResetPosition();
    Enc(a, true, 1); Enc(a, true, 1); Run(a, 6000); Save(a, "s6.pgm"); }
  return 0;
}
