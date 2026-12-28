// Glitch set: g++ -std=c++17 -O2 -Wall -Wextra -fsanitize=address,undefined -I../../src fx_glitch_test.cc
#include <cstdio>
#include <vector>
#include "fx/FX_DSP.h"
static int bad = 0;
static void Check(bool ok, const char *what) { printf("%-4s %s\n", ok ? "ok" : "FAIL", what); if (!ok) ++bad; }
static const float kSr = 44117.f;

struct Rig {
  std::vector<int16_t> echo, rep;
  fx::Core core; fx::Live live; long n = 0;
  float peak = 0.f; bool finite = true;
  explicit Rig(bool with_echo = true) : echo((int)(kSr * 0.75f)), rep((int)(kSr * 0.52f) * 2) {
    core.Init(kSr);
    core.SetBuffers(with_echo ? echo.data() : nullptr, (int)echo.size(), rep.data(), (int)rep.size() / 2);
    core.Reset(); live.beat_s = 0.5f;
  }
  // a drum-like hit every half second, or a steady sine
  static float Drum(long i) {
    const float t = (float)(i % (long)(kSr / 2)) / kSr;
    return 0.8f * expf(-t * 25.f) * sinf(6.2831853f * 180.f * t + 1.2f);
  }
  std::vector<float> Run(const fx::Params &p, int blocks, bool drums = true) {
    std::vector<float> out;
    for (int b = 0; b < blocks; ++b) {
      float l[128], r[128];
      for (int i = 0; i < 128; ++i, ++n) l[i] = r[i] = drums ? Drum(n) : 0.5f * sinf(6.2831853f * 90.f * n / kSr);
      core.Process(l, r, 128, p, live);
      for (int i = 0; i < 128; ++i) {
        if (!std::isfinite(l[i])) finite = false;
        if (fabsf(l[i]) > peak) peak = fabsf(l[i]);
        out.push_back(l[i]);
      }
    }
    return out;
  }
};

static float MaxDiff(const std::vector<float> &a, const std::vector<float> &b) {
  float d = 0.f;
  for (size_t i = 0; i < a.size(); ++i) if (fabsf(a[i] - b[i]) > d) d = fabsf(a[i] - b[i]);
  return d;
}

int main() {
  const fx::Params d;
  Check(fx::Glitch(d, 0).crush == 0 && fx::Glitch(d, 0).stutter == 0.f, "0 % changes nothing");
  Check(fx::Glitch(d, -100).crush == 1000 && fx::Glitch(d, -40).crush == 600, "CRUSH follows the same curve");
  const int at[6] = { 0, 10, 40, 60, 80, 96 };
  bool zones = true; for (int z = 0; z < 6; ++z) zones = zones && fx::StutterZone(at[z]) == z;
  Check(zones && fx::Glitch(d, 10).stutter == 1.f && fx::Glitch(d, 80).stutter == 0.125f && fx::Glitch(d, 100).stutter_rev,
        "STUTTER: 1/4, 1/8, 1/16, 1/32, reverse");
  // stacking: both sets reach the sound
  const fx::Params s = fx::Glitch(fx::Morph(d, -100), -100);
  Check(s.filter == -85 && s.drive == 100 && s.crush == 1000, "stacks on DARK");

  // STUTTER: loops the last hit, in time
  for (int m : { 10, 40, 60, 80 }) {
    Rig rig(false);
    rig.Run(d, 600);
    const std::vector<float> o = rig.Run(fx::Glitch(d, m), 700);
    const int len = fx::FitSamples(0.5f * fx::Glitch(d, m).stutter, kSr, (int)rig.rep.size() / 2);
    float diff = 0.f, loud = 0.f, head = 0.f;
    for (int i = 40000; i < 60000; ++i) { diff = fmaxf(diff, fabsf(o[i] - o[i + len])); loud = fmaxf(loud, fabsf(o[i])); }
    for (int i = 0; i < 20000; ++i) head = fmaxf(head, fabsf(o[40000 + i]));
    printf("     %3d %%: loop %d samples, peak in loop %.2f\n", m, len, loud);
    Check(rig.core.looping() && diff < 0.001f && head > 0.5f, "stutter repeats and holds the hit");
    rig.Run(d, 10);                                       // the 4 ms fade back to live
    Rig ref(false); ref.Run(d, 1310);
    Check(!rig.core.looping() && MaxDiff(rig.Run(d, 400), ref.Run(d, 400)) < 1e-6f, "back to clean is clean");
  }
  // busy drums: hits every 1/8 and 1/16 must not stop a long stutter from starting
  for (int per : { (int)(kSr / 4), (int)(kSr / 8) }) {
    Rig rig(false);
    auto run = [&](const fx::Params &p, int blocks) {
      for (int b = 0; b < blocks; ++b) {
        float l[128], r[128];
        for (int i = 0; i < 128; ++i, ++rig.n) {
          const long at_ = rig.n % per;
          l[i] = r[i] = 0.7f * expf(-at_ / kSr * 60.f) * sinf(at_ * 0.05f + 1.2f);
        }
        rig.core.Process(l, r, 128, p, rig.live);
      }
    };
    run(d, 600);
    run(fx::Glitch(d, 10), 200);
    const bool started = rig.core.looping();
    run(fx::Glitch(d, 80), 300);          // down to 1/32 ...
    run(fx::Glitch(d, 10), 300);          // ... and the full 1/4 is still there
    Check(started && rig.core.looping() && rig.core.loop_length() == 22059, "busy drums: 1/4 starts and comes back");
  }
  // start straight in at 1/32, then open up to 1/4
  {
    Rig rig(false); rig.Run(d, 600);
    rig.Run(fx::Glitch(d, 80), 400);
    rig.Run(fx::Glitch(d, 10), 800);
    Check(rig.core.loop_length() == 22059, "starting short still opens to the full beat");
  }
  // no hits (a steady tone) still stutters
  { Rig rig; rig.Run(d, 600, false); rig.Run(fx::Glitch(d, 60), 100, false); Check(rig.core.looping(), "steady sound stutters too"); }
  // the repeat gate still works by itself and wins over STUTTER
  { Rig rig; rig.Run(d, 600); rig.live.repeating = true; rig.Run(fx::Glitch(d, 80), 100); Check(rig.core.looping(), "repeat gate still works"); }

  // CRUSH: stays in range, makes a difference, silent in = silent out, goes back exactly
  {
    Rig a(false), b(false);
    a.Run(d, 300); b.Run(d, 300);
    const std::vector<float> x = a.Run(fx::Glitch(d, -100), 600), y = b.Run(d, 600);
    Check(a.finite && a.peak <= 1.f && MaxDiff(x, y) > 0.1f, "crush is heard and stays in range");
    a.Run(d, 400); b.Run(d, 400);
    Check(MaxDiff(a.Run(d, 100), b.Run(d, 100)) < 1e-6f, "crush off is exactly clean");
  }
  // sweeps with random sounds, stacked on everything, then silence: bounded and dies away
  bool safe = true, dies = true;
  for (uint32_t seed = 1; seed < 9; ++seed) {
    Rig rig;
    const fx::Flavour fl = fx::RandomFlavour(seed * 331u);
    const fx::Grit g = fx::RandomGrit(seed * 977u);
    int m = 0;
    for (int step = 0; step < 80; ++step) {
      m = fx::MorphStep(m, step < 40 ? -1 : 1);
      rig.Run(fx::Glitch(fx::Morph(d, step & 8 ? -90 : 0, fl), m, g), 12);
    }
    for (int step = 0; step < 40; ++step) rig.Run(fx::Glitch(fx::Morph(d, -100, fl), -100, g), 20, step < 20);
    safe = safe && rig.finite && rig.peak <= 1.f;
    fx::Params off = d; off.feedback = 45;
    rig.Run(off, 3000, false);   // let it all settle on a tone
    const std::vector<float> tail = rig.Run(off, 100, false);
    for (float v : tail) dies = dies && fabsf(v) < 0.7f;
  }
  Check(safe, "random sweeps: no bad numbers, never over");
  Check(dies, "settles back down");
  bool in = true;
  for (uint32_t s = 0; s < 3000; ++s) {
    const fx::Grit g = fx::RandomGrit(s * 13u);
    in = in && g.rate >= 8 && g.rate <= 24 && g.bits >= 4 && g.bits <= 8 && g.reso >= 50 && g.reso <= 85
            && g.rev_from >= 80 && g.rev_from <= 94;
  }
  Check(in, "random stays in limits");
  puts(bad ? "FAILED" : "ALL PASSED");
  return bad;
}
