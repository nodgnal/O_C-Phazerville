// Host test for JF_Engine.h:  g++ -std=c++14 -O2 -Wall -I.. engine_test.cc -o engine_test && ./engine_test
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include "JF_Engine.h"
using namespace jf;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static std::string Pattern(int steps, int pulses, int rot) {
  std::string s;
  for (int i = 0; i < steps; ++i) s += EuclidHit(i, steps, pulses, rot) ? 'x' : '.';
  return s;
}

int main() {
  // 1. Every ratio denominator divides the super-cycle, numerators fit the 32-bit product.
  for (int i = 0; i < kNumRatios; ++i) {
    CHECK(kSuperBeats % kRatios[i].den == 0, "den %d does not divide super", kRatios[i].den);
    CHECK((uint64_t)kSuperBeats * kRatios[i].num < 0xFFFFFFFFULL, "num %d overflows", kRatios[i].num);
  }
  printf("%d ratios ok\n", kNumRatios);

  // 2. Euclid presets match the known rhythms and are maximally even.
  CHECK(Pattern(8, 3, 0) == "x..x..x.", "tresillo %s", Pattern(8,3,0).c_str());
  CHECK(Pattern(8, 5, 2) == "x.xx.xx.", "cinquillo %s", Pattern(8,5,2).c_str());
  CHECK(Pattern(16, 5, 10) == "x..x..x...x..x..", "bossa %s", Pattern(16,5,10).c_str());
  CHECK(Pattern(12, 7, 4) == "x.xx.x.xx.x.", "bell %s", Pattern(12,7,4).c_str());
  CHECK(Pattern(16, 4, 0) == "x...x...x...x...", "4floor");
  CHECK(Pattern(16, 4, 2) == "..x...x...x...x.", "offbeat %s", Pattern(16,4,2).c_str());
  CHECK(Pattern(16, 2, 4) == "....x.......x...", "backbeat %s", Pattern(16,2,4).c_str());
  for (int n = 1; n <= 32; ++n) for (int k = 0; k <= n; ++k) {
    std::string p = Pattern(n, k, 0); int cnt = 0; for (char c : p) cnt += c == 'x';
    CHECK(cnt == k, "E(%d,%d) has %d hits", k, n, cnt);
    if (k >= 2 && k < n) {                       // gaps differ by at most 1
      int first = p.find('x'), prev = first, mn = 99, mx = 0;
      for (int i = first + 1; i <= n + first; ++i) if (p[i % n] == 'x') { int g = i - prev; mn = g < mn ? g : mn; mx = g > mx ? g : mx; prev = i; }
      CHECK(mx - mn <= 1, "E(%d,%d) uneven %s", k, n, p.c_str());
    }
  }
  for (int i = 0; i < kNumEuclid; ++i) {         // table entries are valid
    CHECK(kEuclid[i].pulses <= kEuclid[i].steps, "preset %s", kEuclid[i].name);
    CHECK(kEuclid[i].steps == 0 || kEuclid[i].rot < kEuclid[i].steps, "preset rot %s", kEuclid[i].name);
  }

  // 3. Lanes lock to the master: count rising edges over 64 beats at 120 BPM for each ratio.
  //    1 beat = 0.5 s = 8333.33 ticks at 60 us.
  for (int ri = 0; ri < kNumRatios; ++ri) {
    Engine e; e.Init();
    for (int l = 0; l < kLanes; ++l) { e.lane[l].shape = SHAPE_GATE; e.lane[l].prob = 100; e.ApplyPreset(l, kEuclidOff); }
    e.SetRatio(0, ri); e.lane[0].width = 50; e.lane[0].level = 50;
    e.ResetPosition();
    const Ratio r = kRatios[ri];
    const int beats = r.den >= 64 ? (int)r.den * 2 : 64;
    // Fast-forward: jump the master instead of simulating 10^9 ticks for the slow ratios.
    // Edge counting is done by cycle counter; lane 0 phase must wrap num*beats/den times.
    uint64_t total_ticks = (uint64_t)beats * 8333;      // approx, we compare against actual position
    if (total_ticks > 3000000) total_ticks = 3000000;   // cap simulation cost
    for (uint64_t t = 0; t < total_ticks; ++t) e.Tick();
    double pos = e.beat + e.frac / 4294967296.0;
    double expect = pos * r.num / r.den;
    double got = e.st[0].cycle + e.st[0].phase / 4294967296.0;
    CHECK(fabs(got - expect) < 1e-6, "ratio %d/%d: cycles %f expected %f", r.num, r.den, got, expect);
  }

  // 4. Tempo accuracy: 120 BPM for 60 s of ticks = 120 beats.
  { Engine e; e.Init(); e.SetBpm10(1200); e.ResetPosition();
    for (int t = 0; t < 1000000; ++t) e.Tick();       // 1e6 ticks * 60 us = 60 s
    double pos = e.beat + e.frac / 4294967296.0;
    CHECK(fabs(pos - 120.0) < 0.001, "tempo: %f beats in 60 s", pos);
    e.SetBpm10(100); e.ResetPosition(); for (int t = 0; t < 1000000; ++t) e.Tick();
    pos = e.beat + e.frac / 4294967296.0; CHECK(fabs(pos - 10.0) < 0.001, "10 BPM: %f", pos);
    e.SetBpm10(3300); e.ResetPosition(); for (int t = 0; t < 1000000; ++t) e.Tick();
    pos = e.beat + e.frac / 4294967296.0; CHECK(fabs(pos - 330.0) < 0.01, "330 BPM: %f", pos); }

  // 5. Euclid on a running gate lane: x4, 4FLOOR -> exactly 4 gates per 16 ticks-of-cycle (one bar).
  { Engine e; e.Init(); e.SetBpm10(1200);
    for (int l = 1; l < kLanes; ++l) e.lane[l].mute = 1;
    e.ResetPosition();
    int rising = 0; bool prev = false; int bar_ticks = 8333 * 4 * 8;   // 8 bars
    for (int t = 0; t < bar_ticks; ++t) { e.Tick(); bool hi = e.out[0] > 3000; if (hi && !prev) ++rising; prev = hi; }
    CHECK(rising == 32, "4floor: %d gates in 8 bars (want 32)", rising); }

  // 6. Wrap of the super-cycle keeps phases continuous.
  { Engine e; e.Init(); e.SetRatio(0, FindRatio(1, 3)); e.ResetPosition();
    e.beat = kSuperBeats - 1; e.frac = 0xFFFFFF00u;
    uint32_t last = 0; bool first = true; int wraps = 0;
    for (int t = 0; t < 20000; ++t) { e.Tick(); uint32_t ph = e.st[0].phase;
      if (!first && ph < last) ++wraps; last = ph; first = false; }
    CHECK(wraps == 0, "unexpected phase wraps across super-cycle: %d", wraps);
    CHECK(e.beat < 3, "beat wrapped to %u", e.beat); }

  // 7. Output range: bipolar sine +-10 V, clamp, mute rest, level inversion.
  { Engine e; e.Init(); e.SetRatio(4, FindRatio(1, 1)); e.lane[4].shape = SHAPE_SINE; e.lane[4].level = 100; e.lane[4].offset = 0;
    e.ResetPosition(); int32_t mn = 1 << 30, mx = -(1 << 30);
    for (int t = 0; t < 20000; ++t) { e.Tick(); mn = e.out[4] < mn ? e.out[4] : mn; mx = e.out[4] > mx ? e.out[4] : mx; }
    CHECK(mx > 15300 && mx <= 15360, "sine max %d", mx);
    CHECK(mn < -15300 && mn >= -15360, "sine min %d", mn);
    e.lane[4].level = 100; e.lane[4].offset = 100; mx = -(1 << 30);
    for (int t = 0; t < 20000; ++t) { e.Tick(); mx = e.out[4] > mx ? e.out[4] : mx; }
    CHECK(mx == 15360, "clamped at +10 V, got %d", mx);
    e.out_max = 7680; e.out_min = -4608;               // a -3..+5 V style range
    for (int t = 0; t < 20000; ++t) { e.Tick(); CHECK(e.out[4] <= 7680 && e.out[4] >= -4608, "range clamp %d", e.out[4]); }
    e.lane[4].mute = 1; e.lane[4].offset = 20; e.Tick(); CHECK(e.out[4] == 3072, "mute rest = offset: %d", e.out[4]); }

  // 8. Probability and looped randomness: same loop -> same decisions; prob ~ honoured.
  { Engine e; e.Init();
    int hits = 0, n = 20000; for (int i = 0; i < n; ++i) hits += (Rand32(1234, 3, i, 1) % 100) < 30;
    CHECK(abs(hits - n * 30 / 100) < 400, "30%% prob gave %d / %d", hits, n);
    e.lane[3].loop = 8; e.lane[3].prob = 50; e.lane[3].seed = 77; e.lane[3].shape = SHAPE_RANDOM;
    uint32_t a[24]; for (int c = 0; c < 24; ++c) { e.st[3].cycle = c; e.ApplyPreset(3, kEuclidOff); a[c] = (e.st[3].active ? 1 : 0) | ((uint32_t)e.st[3].rnd_cur << 1); }
    for (int c = 0; c < 16; ++c) CHECK(a[c] == a[c + 8], "loop of 8 not repeating at %d", c); }

  // 9. External clock: lanes lock to pulses; no run-ahead; reset lands the next pulse on position 0.
  { Engine e; e.Init(); e.ext_sync = true; e.ext_ppqn = 4; e.ResetPosition();
    const int period = 2000;   // ticks between pulses (= 120 ms) -> 125 BPM at 4 ppqn... 
    int total_pulses = 64;
    for (int p = 0; p < total_pulses; ++p) { e.ExtPulse(); for (int t = 0; t < period; ++t) e.Tick(); }
    double pos = e.beat + e.frac / 4294967296.0;
    // 64 pulses at 4 ppqn = 16 beats; last pulse sits at pulse index 63 -> beat 15.75, then up to just under 16.0
    CHECK(pos > 15.7 && pos < 16.0, "ext position %f", pos);
    // stop sending pulses: position must freeze below the next pulse slot
    for (int t = 0; t < 100000; ++t) e.Tick();
    double pos2 = e.beat + e.frac / 4294967296.0; CHECK(pos2 < 16.0 && pos2 >= pos, "ext run-ahead %f", pos2);
    e.ResetPosition(); e.ExtPulse(); CHECK(e.beat == 0 && e.frac == 0, "reset then pulse at %u/%u", e.beat, e.frac); }

  // 10. Shapes stay within +-1 and start/end where expected.
  { Engine e; e.Init();
    for (int sh = 0; sh < SHAPE_COUNT; ++sh) for (int w = 1; w <= 100; w += 11) {
      e.lane[0].shape = sh; e.lane[0].width = w; e.lane[0].level = 100; e.lane[0].offset = 0; e.st[0].active = true; e.st[0].rnd_cur = 20000; e.st[0].rnd_prev = -20000;
      e.SetRatio(0, FindRatio(1,1)); e.ResetPosition();
      for (int t = 0; t < 8333; ++t) { e.Tick(); CHECK(e.out[0] >= -15360 && e.out[0] <= 15360, "shape %d out of range", sh); }
    } }

  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails != 0;
}
