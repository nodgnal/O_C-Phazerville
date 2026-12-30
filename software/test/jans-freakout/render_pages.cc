// Renders the three lane pages (SOUND, PATTERN, MOD) of v6.5 to PGM files.
// g++ -std=c++17 -Istub -I.. render_pages.cc -o render_pages && ./render_pages
#include "HSApplication.h"
#define private public
#include "JansFreakout.h"
#undef private
static void Enc(AppJansFreakout &a, bool left, int v) { UI::Event e{UI::EVENT_ENCODER, (uint16_t)(left ? OC::CONTROL_ENCODER_L : OC::CONTROL_ENCODER_R), v}; a.HandleEncoderEvent(e); }
static void Btn(AppJansFreakout &a, int c) { UI::Event d{UI::EVENT_BUTTON_DOWN, (uint16_t)c, 0}, e{UI::EVENT_BUTTON_PRESS, (uint16_t)c, 0}; a.HandleButtonEvent(d); a.HandleButtonEvent(e); }
static void Run(AppJansFreakout &a, int t) { OC::IOFrame f; for (int i = 0; i < t; ++i) a.Process(&f); }
static void Save(AppJansFreakout &a, const char *name) {
  screen().clear(); a.DrawMenu();
  FILE *f = fopen(name, "wb"); fprintf(f, "P5 128 64 255\n");
  for (int y = 0; y < 64; ++y) for (int x = 0; x < 128; ++x) fputc(screen().px[y][x] == '#' ? 255 : 0, f);
  fclose(f);
}
int main() {
  static AppJansFreakout a; a.Init();
  a.engine.LoadKit(1); a.ApplyScales(); a.engine.ResetPosition(); Run(a, 7000);
  Save(a, "s1.pgm");                                   // lane 1 GATE, SOUND
  Btn(a, OC::CONTROL_BUTTON_A); Save(a, "s2.pgm");     // lane 1 PATTERN
  Btn(a, OC::CONTROL_BUTTON_A);                        // MOD
  a.engine.mod[0] = {1, jf::JM_DENSITY, 20, 0}; a.engine.mod[1] = {2, jf::JM_BIAS, 10, 4}; a.engine.mod[2] = {jf::kModTargetAll, jf::JM_BANK, 20, 0};
  Run(a, 200); Save(a, "s3.pgm");                      // lane 1 MOD
  Btn(a, OC::CONTROL_BUTTON_A); Enc(a, true, 1); Run(a, 200); Save(a, "s4.pgm");   // lane 2 PITCH, SOUND
  Btn(a, OC::CONTROL_BUTTON_A); Save(a, "s5.pgm");     // lane 2 PATTERN (follower: FL only)
  Btn(a, OC::CONTROL_BUTTON_A); Save(a, "s6.pgm");     // lane 2 MOD
  return 0;
}
