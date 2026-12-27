// Morph: g++ -std=c++17 -O2 -Wall -Wextra -fsanitize=address,undefined -I../../src fx_morph_test.cc
#include <cstdio>
#include <vector>
#include "fx/FX_DSP.h"
static int bad = 0;
static void Check(bool ok, const char *what) { printf("%-4s %s\n", ok ? "ok" : "FAIL", what); if (!ok) ++bad; }
int main() {
  fx::Params d;
  const fx::Params z = fx::Morph(d, 0);
  Check(z.filter == d.filter && z.reso == d.reso && z.send == d.send && z.feedback == d.feedback, "0 % changes nothing");
  const fx::Params a = fx::Morph(d, -100), b = fx::Morph(d, 100);
  Check(a.filter == -70 && a.send == 60 && a.feedback == 70 && a.reso == 35, "DARK at 100 %");
  Check(b.filter == 70 && b.send == 60 && b.feedback == 70, "LIFT at 100 %");
  fx::Params hot; hot.filter = -90; hot.feedback = 95; hot.send = 80; hot.reso = 90;
  const fx::Params h = fx::Morph(hot, -100);
  Check(h.filter == -90 && h.feedback == 95 && h.send == 80 && h.reso == 90, "never turns a setting back down");
  bool mono = true; int last = 0;
  for (int m = 0; m <= 100; m += 5) { const int f = fx::Morph(d, -m).filter; mono = mono && f <= last; last = f; }
  Check(mono, "filter moves one way");

  // sweep up, snap to clean, on a 90 Hz sine at half scale
  const float sr = 44117.f;
  std::vector<int16_t> echo((int)(sr * 0.75f)), rep((int)(sr * 0.5f) * 2);
  for (int run = 0; run < 4; ++run) {
    const bool lift = run & 1;
    const fx::Flavour fl = run < 2 ? fx::Flavour() : fx::RandomFlavour(1234567u + run);
    fx::Core core; core.Init(sr);
    core.SetBuffers(echo.data(), (int)echo.size(), rep.data(), (int)rep.size() / 2);
    core.Reset();
    fx::Live live; live.throwing = live.repeating = false; live.beat_s = 0.5f;
    float l[128], r[128], prev = 0.f, step = 0.f, peak = 0.f; long n = 0;
    for (int blk = 0; blk < 1400; ++blk) {
      const int m = blk < 800 ? (blk / 40) * 5 : 0;
      for (int i = 0; i < 128; ++i, ++n) l[i] = r[i] = 0.5f * sinf(6.2831853f * 90.f * n / sr);
      core.Process(l, r, 128, fx::Morph(d, lift ? m : -m, fl), live);
      for (int i = 0; i < 128; ++i) {
        const float s = fabsf(l[i] - prev); prev = l[i];
        if (s > step) step = s;
        if (fabsf(l[i]) > peak) peak = fabsf(l[i]);
      }
    }
    printf("     %s: peak %.3f, largest sample step %.4f\n", lift ? "LIFT" : "DARK", peak, step);
    Check(peak <= 1.f && step < 0.05f, lift ? "LIFT sweep: no clip, no click" : "DARK sweep: no clip, no click");
  }
  bool in = true, varied = false;
  for (uint32_t s = 0; s < 5000; ++s) {
    const fx::Flavour f = fx::RandomFlavour(s * 977u);
    in = in && f.reso >= 10 && f.reso <= 60 && f.send >= 30 && f.send <= 80 && f.feedback >= 40 && f.feedback <= 80
            && f.echo_div >= 0 && f.echo_div < fx::kEchoDivs;
    varied = varied || f.send != fx::RandomFlavour(0).send;
  }
  Check(in && varied, "random stays in limits and varies");
  const fx::Flavour rf = fx::RandomFlavour(99);
  const fx::Params c = fx::Morph(d, 0, rf);
  Check(c.filter == d.filter && c.send == d.send && c.echo_div == d.echo_div, "random leaves clean alone");
  puts(bad ? "FAILED" : "ALL PASSED");
  return bad;
}
