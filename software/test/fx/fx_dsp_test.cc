// g++ -std=c++17 -O2 -Wall -Wextra -fsanitize=address,undefined -I../../src fx_dsp_test.cc -o t && ./t
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "fx/FX_DSP.h"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static float SineRms(fx::Core &c, const fx::Params &p, float hz, float sr, float amp = 0.5f) {
  double sum = 0; int count = 0;
  float l[128], r[128]; long t = 0;
  for (int b = 0; b < 400; ++b) {
    for (int i = 0; i < 128; ++i, ++t) l[i] = r[i] = amp * sinf(6.2831853f * hz * t / sr);
    c.Process(l, r, 128, p);
    if (b >= 200) for (int i = 0; i < 128; ++i) { sum += l[i] * l[i]; ++count; }
  }
  return (float)sqrt(sum / count);
}

int main() {
  for (float sr : { 44100.f, 48000.f }) {
    fx::Core c; c.Init(sr);
    fx::Params p;
    CHECK(p.mono, "input does not default to mono");
    p.mono = false;                      // the stereo checks below need both inputs

    // filter off, level 100: bit-for-bit the same as the input
    float l[128], r[128], l0[128], r0[128];
    bool same = true;
    for (int b = 0; b < 200; ++b) {
      for (int i = 0; i < 128; ++i) { l[i] = l0[i] = (rand() % 2000 - 1000) / 1001.f; r[i] = r0[i] = (rand() % 2000 - 1000) / 1001.f; }
      c.Process(l, r, 128, p);
      for (int i = 0; i < 128; ++i) if (l[i] != l0[i] || r[i] != r0[i]) same = false;
    }
    CHECK(same, "dry path changed the signal");

    const float ref = 0.5f / sqrtf(2.f);
    auto db = [&](float v) { return 20.f * log10f(v / ref + 1e-9f); };
    c.Reset(); p.filter = -100;
    CHECK(db(SineRms(c, p, 5000, sr)) < -30, "low-pass does not cut highs");
    c.Reset(); p.filter = -50;
    CHECK(fabsf(db(SineRms(c, p, 60, sr))) < 1, "low-pass changes the kick");
    c.Reset(); p.filter = 100;
    CHECK(db(SineRms(c, p, 100, sr)) < -30, "high-pass does not cut lows");
    CHECK(fabsf(db(SineRms(c, p, 15000, sr, 0.5f))) < 1.5f, "high-pass changes the highs");

    c.Reset(); p = fx::Params(); p.level = 50;
    CHECK(fabsf(db(SineRms(c, p, 1000, sr)) + 6.02f) < 0.1f, "level 50%% is not -6 dB");

    // mono: left feeds both
    c.Reset(); p = fx::Params(); p.mono = true;
    for (int i = 0; i < 128; ++i) { l[i] = 0.25f; r[i] = -0.7f; }
    c.Process(l, r, 128, p);
    CHECK(l[100] == 0.25f && r[100] == 0.25f, "mono does not copy left to right");

    // meters and clip
    c.Reset(); p = fx::Params();
    for (int i = 0; i < 128; ++i) l[i] = r[i] = 0.5f;
    c.Process(l, r, 128, p);
    CHECK(c.in_peak == 0.5f && c.out_peak == 0.5f && !c.clipped, "meter wrong");
    l[0] = 1.0f; c.Process(l, r, 128, p);
    CHECK(c.clipped, "clip not flagged");

    // abuse: every setting jumping, full-scale noise, odd block sizes
    c.Reset();
    float worst = 0; bool finite = true;
    for (int b = 0; b < 20000; ++b) {
      p.filter = rand() % 301 - 150; p.reso = rand() % 151 - 25; p.level = rand() % 151 - 25;
      p.mono = rand() & 1; p.bypass = !(rand() % 10);
      const int n = 1 + rand() % 128;
      for (int i = 0; i < n; ++i) { l[i] = (rand() & 1) ? 1.f : -1.f; r[i] = (rand() % 2001 - 1000) / 1000.f; }
      c.Process(l, r, n, p);
      for (int i = 0; i < n; ++i) { if (!std::isfinite(l[i]) || !std::isfinite(r[i])) finite = false;
        worst = fmaxf(worst, fmaxf(fabsf(l[i]), fabsf(r[i]))); }
    }
    CHECK(finite && worst <= 1.0f, "unstable: finite=%d peak=%f", finite, worst);

    // no click when a setting jumps: filter end to end, OFF, and dry compare
    for (int reso : { 0, 60 }) {
      c.Reset(); p = fx::Params(); p.reso = reso;
      float prev = 0, jump = 0; long t = 0;
      const int seq[] = { -100, 100, -100, 0, 100, 0, -3, 3, -3 };
      for (int b = 0; b < 1800; ++b) {
        p.filter = seq[(b / 100) % 9]; p.bypass = (b / 250) & 1;
        for (int i = 0; i < 128; ++i, ++t) l[i] = r[i] = 0.3f * sinf(6.2831853f * 100 * t / sr);
        c.Process(l, r, 128, p);
        for (int i = 0; i < 128; ++i) { if (b) jump = fmaxf(jump, fabsf(l[i] - prev)); prev = l[i]; }
      }
      CHECK(jump < 0.04f, "click on jump, reso %d: step %f", reso, jump);
      printf("sr %.0f reso %d largest step on jumps %.4f\n", sr, reso, jump);
    }

    // no click: sweep the whole filter range on a low tone, watch the largest step
    for (int reso : { 0, 60 }) {
      c.Reset(); p = fx::Params(); p.reso = reso;
      float prev = 0, jump = 0; long t = 0;
      for (int b = 0; b < 2000; ++b) {
        p.filter = -100 + b / 10;
        for (int i = 0; i < 128; ++i, ++t) l[i] = r[i] = 0.3f * sinf(6.2831853f * 100 * t / sr);
        c.Process(l, r, 128, p);
        for (int i = 0; i < 128; ++i) { if (b) jump = fmaxf(jump, fabsf(l[i] - prev)); prev = l[i]; }
      }
      CHECK(jump < 0.03f, "click in sweep, reso %d: step %f", reso, jump);
      printf("sr %.0f reso %d largest step in sweep %.4f\n", sr, reso, jump);
    }
  }
  printf(fails ? "%d FAILED\n" : "ALL PASSED\n", fails);
  return fails != 0;
}
