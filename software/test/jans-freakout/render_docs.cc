// Draws every page of the app, from the real code, for the manual (d_*.pgm).
// g++ -std=c++17 -Istub -I.. render_docs.cc -o render_docs && ./render_docs
#include "HSApplication.h"
#define private public
#include "JansFreakout.h"
#undef private
typedef AppJansFreakout A;
static void Run(A &a, int t) { OC::IOFrame f; for (int i = 0; i < t; ++i) a.Process(&f); }
static void Save(A &a, const char *name) {
  screen().clear(); a.DrawMenu();
  FILE *f = fopen(name, "wb"); fprintf(f, "P5 128 64 255\n");
  for (int y = 0; y < 64; ++y) for (int x = 0; x < 128; ++x) fputc(screen().px[y][x] == '#' ? 255 : 0, f);
  fclose(f);
}
static void Cursor(A &a, int p) { int8_t l[A::P_COUNT]; int n = a.BuildList(a.lane_sel, l); for (int k = 0; k < n; ++k) if (l[k] == p) a.cursor = (int8_t)k; }
static void Acid(A &a) { a.Init(); a.page = A::PAGE_LANE; a.engine.LoadKit(1); a.ApplyScales(); a.engine.ResetPosition(); a.engine.running = true; }
int main() {
  { static A a; a.Init(); a.page = A::PAGE_LANE; a.engine.running = true; Run(a, 9000); Save(a, "d01_sound_trig.pgm"); }
  { static A a; Acid(a); Run(a, 7000); a.lane_page = A::LP_PATTERN; a.lane_sel = 0; Cursor(a, A::P_DENS); Save(a, "d02_pattern_gate.pgm"); }
  { static A a; Acid(a); Run(a, 11000); a.lane_sel = 1; Cursor(a, A::P_RANGE); Save(a, "d03_sound_pitch.pgm"); }
  { static A a; a.Init(); a.page = A::PAGE_LANE; a.engine.running = true; Run(a, 5000); a.lane_sel = 4; a.engine.lane[4].skew = 30; Cursor(a, A::P_SKEW); Save(a, "d04_sound_cv.pgm"); }
  { static A a; Acid(a); a.engine.mod[0] = {1, jf::JM_DENSITY, 10, 4}; a.engine.mod[1] = {5, jf::JM_LEVEL, 20, 0}; a.engine.mod[2] = {jf::kModTargetAll, jf::JM_BANK, 20, 0};
    Run(a, 4000); a.lane_page = A::LP_MOD; a.lane_sel = 0; Save(a, "d05_mod.pgm"); }
  { static A a; a.Init(); a.page = A::PAGE_LANE; a.engine.running = true; a.engine.lane[4].shape = jf::SHAPE_TRIANGLE; a.engine.lane[4].att = 20; a.engine.lane[4].dec = 40; a.engine.lane[4].skew = -30;
    Run(a, 6000); a.lane_sel = 4; a.lane_page = A::LP_SCOPE; a.scope_vs = 6; Save(a, "d06_scope.pgm");
    a.scope_cursor = A::SF_ATT; Save(a, "d19_scope_envelope.pgm"); }
  { static A a; Acid(a); HS::mock_cv[0] = 3 * 1536; a.engine.mod[0] = {1, jf::JM_DENSITY, 20, 0}; a.page = A::PAGE_CV; Run(a, 3000); Save(a, "d07_cv.pgm"); HS::mock_cv[0] = 0; }
  { static A a; Acid(a); a.page = A::PAGE_GLOBAL; Run(a, 3000); Save(a, "d08_global.pgm"); }
  { static A a; Acid(a); Run(a, 30000); a.page = A::PAGE_PLAY; a.engine.lane[6].lock = 1; a.lane_sel = 0; a.play_set = A::PS_SEED; a.engine.RollSeed(0); Save(a, "d09_play_seed.pgm");
    a.play_set = A::PS_DENS; Save(a, "d10_play_density.pgm");
    a.play_adj = true; a.play_all = true; a.play_set = A::PS_TIE; Save(a, "d11_play_tie_all.pgm");
    a.play_adj = false; a.play_all = false; a.lane_sel = 1; a.play_set = A::PS_SLIDE; Save(a, "d12_play_slide.pgm");
    a.play_adj = true; a.lane_sel = 3; a.play_set = A::PS_XDROP; a.engine.lane[2].xdrop = a.engine.lane[3].xdrop = 1; Save(a, "d13_play_xdrop.pgm");
    a.play_adj = false; a.engine.Freakout(); a.play_set = A::PS_SEED; Save(a, "d14_play_freakout.pgm"); }
  { static A a; Acid(a); Run(a, 6000); a.lane_sel = 0; a.engine.SelectBank(0, 1); a.lane_page = A::LP_PATTERN; Cursor(a, A::P_BANK); Save(a, "d15_bank_wait.pgm"); }
  { static A a; a.Init(); a.page = A::PAGE_LANE; a.engine.running = true; a.engine.lane[0].xdrop = a.engine.lane[1].xdrop = 1; Run(a, 4000); a.engine.XPress(); a.lane_sel = 0; Cursor(a, A::P_XDROP); Run(a, 50); Save(a, "d16_xdrop_out.pgm"); }
  // v7.7: the PATTERN page's Seed row: a roll waiting for the bar, and typing a seed (hold right)
  { static A a; Acid(a); Run(a, 30000); a.lane_sel = 0; a.lane_page = A::LP_PATTERN; Cursor(a, A::P_SEED);
    a.isEditing = true; a.ResetCursor(); a.engine.RollSeed(0); Save(a, "d17_pattern_seed_roll.pgm");
    a.isEditing = false; a.engine.CancelSeed(0); a.seed_num = 40211; a.seed_digit = 3; Save(a, "d18_pattern_seed_type.pgm"); }
  { static A a; Acid(a); Run(a, 30000); a.page = A::PAGE_PLAY; a.lane_sel = 0; a.play_set = A::PS_LOOP; a.play_adj = true; a.engine.lane[0].loop = 4;
    a.engine.lane[2].loop = 8; Save(a, "d20_play_loop.pgm"); }
  // v7.9: groups (G1 = lanes 3, 4; G2 = lanes 6, 7), the knob on G1, Probability turned down 20
  { static A a; Acid(a); Run(a, 30000); a.page = A::PAGE_PLAY; a.play_set = A::PS_PROB; a.play_adj = true;
    a.play_grp_mask[0] = 0x0C; a.play_grp_mask[1] = 0x60; a.play_grp = 1;
    for (int i = 0; i < 20; ++i) { UI::Event e{UI::EVENT_ENCODER, (uint16_t)OC::CONTROL_ENCODER_R, -1}; a.HandleEncoderEvent(e); }
    Save(a, "d21_play_groups.pgm");
  // v7.9: the Energy macro, lane 1 at 100 %, then the knob on G1 at 50 %
    a.play_set = A::PS_ENERGY; a.play_grp = 0; a.lane_sel = 0; a.MacroSet(0, 0, 100); a.MacroSet(0, 2, 50); a.MacroSet(0, 3, 50);
    a.play_grp = 1; Save(a, "d22_play_energy.pgm"); }
  return 0;
}
