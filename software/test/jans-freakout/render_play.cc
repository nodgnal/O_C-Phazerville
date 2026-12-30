// Draws the v7.3 PLAY page in six states to PGM files (p*.pgm) for render_png.py.
#include "HSApplication.h"
#define private public
#include "JansFreakout.h"
#undef private
typedef AppJansFreakout A;
static void Save(const char *name) {
  FILE *f = fopen(name, "wb"); fprintf(f, "P5 128 64 255\n");
  for (int y = 0; y < 64; ++y) for (int x = 0; x < 128; ++x) fputc(screen().px[y][x] == '#' ? 255 : 0, f);
  fclose(f);
}
static void Shot(A &a, const char *n) { screen().clear(); a.DrawMenu(); Save(n); }
int main() {
  static A a; a.Init(); a.engine.LoadKit(1); a.engine.ResetPosition(); a.engine.running = true; a.page = A::PAGE_PLAY;
  OC::IOFrame f; for (int t = 0; t < 30000; ++t) a.Process(&f);
  a.lane_sel = 0; a.play_set = A::PS_SEED; a.engine.lane[6].lock = 1; a.engine.RollSeed(0); Shot(a, "p1.pgm");
  a.play_set = A::PS_DENS; Shot(a, "p2.pgm");
  a.lane_sel = 1; a.play_set = A::PS_SLIDE; Shot(a, "p3.pgm");
  a.play_all = true; a.play_set = A::PS_TIE; Shot(a, "p4.pgm");
  a.play_all = false; a.lane_sel = 3; a.play_set = A::PS_XDROP; a.engine.lane[2].xdrop = a.engine.lane[3].xdrop = 1; Shot(a, "p5.pgm");
  a.engine.Freakout(); a.play_set = A::PS_SEED; Shot(a, "p6.pgm");
}
