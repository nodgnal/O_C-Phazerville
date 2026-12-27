// Morph: g++ -std=c++17 -O2 -Wall -Wextra -fsanitize=address,undefined -I../../src fx_morph_test.cc
#include <cstdio>
#include <vector>
#include "fx/FX_DSP.h"
static int bad = 0;
static void Check(bool ok, const char *what) { printf("%-4s %s\n", ok ? "ok" : "FAIL", what); if (!ok) ++bad; }
int main() {
  fx::Params d;
  const fx::Params z = fx::Morph(d, 0, false);
  Check(z.filter == d.filter && z.reso == d.reso && z.send == d.send && z.feedback == d.feedback, "0 % changes nothing");
  const fx::Params a = fx::Morph(d, 100, false), b = fx::Morph(d, 100, true);
  Check(a.filter == -70 && a.send == 60 && a.feedback == 70 && a.reso == 35, "DARK at 100 %");
  Check(b.filter == 70 && b.send == 60 && b.feedback == 70, "RISER at 100 %");
  fx::Params hot; hot.filter = -90; hot.feedback = 95; hot.send = 80; hot.reso = 90;
  const fx::Params h = fx::Morph(hot, 100, false);
  Check(h.filter == -90 && h.feedback == 95 && h.send == 80 && h.reso == 90, "never turns a setting back down");
  bool mono = true; int last = 0;
  for (int m = 0; m <= 100; m += 5) { const int f = fx::Morph(d, m, false).filter; mono = mono && f <= last; last = f; }
  Check(mono, "filter moves one way");

  // sweep up, snap to clean, on a 90 Hz sine at half scale
  const float sr = 44117.f;
  std::vector<int16_t> echo((int)(sr * 0.75f)), rep((int)(sr * 0.5f) * 2);
  for (int riser = 0; riser < 2; ++riser) {
    fx::Core core; core.Init(sr);
    core.SetBuffers(echo.data(), (int)echo.size(), rep.data(), (int)rep.size() / 2);
    core.Reset();
    fx::Live live; live.throwing = live.repeating = false; live.beat_s = 0.5f;
    float l[128], r[128], prev = 0.f, step = 0.f, peak = 0.f; long n = 0;
    for (int blk = 0; blk < 1400; ++blk) {
      const int m = blk < 800 ? (blk / 40) * 5 : 0;
      for (int i = 0; i < 128; ++i, ++n) l[i] = r[i] = 0.5f * sinf(6.2831853f * 90.f * n / sr);
      core.Process(l, r, 128, fx::Morph(d, m, riser), live);
      for (int i = 0; i < 128; ++i) {
        const float s = fabsf(l[i] - prev); prev = l[i];
        if (s > step) step = s;
        if (fabsf(l[i]) > peak) peak = fabsf(l[i]);
      }
    }
    printf("     %s: peak %.3f, largest sample step %.4f\n", riser ? "RISER" : "DARK", peak, step);
    Check(peak <= 1.f && step < 0.05f, riser ? "RISER sweep: no clip, no click" : "DARK sweep: no clip, no click");
  }
  puts(bad ? "FAILED" : "ALL PASSED");
  return bad;
}
