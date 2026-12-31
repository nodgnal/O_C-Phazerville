// v8.4: the plate reverb (Space FX and the FX page's reverb rows).
// g++ -std=c++17 -O1 -I.. fx_reverb_test.cc -o fx_reverb_test && ./fx_reverb_test
#include "fx/FX_DSP.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static const float kSr = 44117.647f;
static const int kBlock = 128;

struct Rig {
  fx::Core core;
  std::vector<int16_t> echo, rep, rv;
  explicit Rig(bool reverb = true) : echo((int)(kSr * 2)), rep((int)(kSr * 2) * 2), rv(fx::Plate::BufferSamples(kSr)) {
    core.Init(kSr);
    core.SetBuffers(echo.data(), (int)echo.size(), rep.data(), (int)rep.size() / 2);
    if (reverb) core.SetReverb(rv.data(), (int)rv.size());
  }
  // n samples of `in` (mono, on both sides), the output into l / r
  void Run(const std::vector<float> &in, std::vector<float> &l, std::vector<float> &r, const fx::Params &p, float beat_s = 0.5f) {
    l.assign(in.begin(), in.end()); r.assign(in.begin(), in.end());
    fx::Live lv; lv.beat_s = beat_s;
    for (size_t i = 0; i < in.size(); i += kBlock) {
      const int n = (int)(in.size() - i < (size_t)kBlock ? in.size() - i : kBlock);
      core.Process(l.data() + i, r.data() + i, n, p, lv);
    }
  }
};
static std::vector<float> Impulse(int len, int at = 0, float v = 0.8f) { std::vector<float> x(len, 0.f); x[at] = v; return x; }
static double Energy(const std::vector<float> &x, int a, int b) { double e = 0; for (int i = a; i < b && i < (int)x.size(); ++i) e += (double)x[i] * x[i]; return e; }
static int FirstOver(const std::vector<float> &x, int from, float t) { for (int i = from; i < (int)x.size(); ++i) if (fabsf(x[i]) > t) return i; return -1; }

int main() {
  const int sec = (int)kSr;
  // ---- 1. memory: about 100 KB, the line layout fits
  { const int n = fx::Plate::BufferSamples(kSr);
    CHECK(n > 40000 && n < 60000, "buffer %d samples (%d bytes)", n, n * 2);
    fx::Core c; c.Init(kSr); std::vector<int16_t> small(n - 1); c.SetReverb(small.data(), n - 1);
    CHECK(!c.has_reverb(), "a buffer too short is refused");
    c.SetReverb(nullptr, 0); CHECK(!c.has_reverb(), "no buffer: no reverb"); }

  // ---- 2. Mix 0 is exactly the sound without a reverb
  { Rig a(true), b(false); fx::Params p; p.send = 30;
    std::vector<float> in(sec); srand(4); for (auto &v : in) v = (rand() % 2001 - 1000) * 0.0006f;
    std::vector<float> la, ra, lb, rb; a.Run(in, la, ra, p); b.Run(in, lb, rb, p);
    bool same = true; for (int i = 0; i < sec; ++i) same &= la[i] == lb[i] && ra[i] == rb[i];
    CHECK(same, "Rev mix 0: bit for bit the same as no reverb"); }

  // ---- 3. an impulse: a stereo tail that decays; more Decay = a longer tail
  { double tail[3]; const int dec[3] = { 20, 60, 95 };
    for (int k = 0; k < 3; ++k) {
      Rig a; fx::Params p; p.rv_mix = 60; p.rv_decay = dec[k];
      std::vector<float> l, r; a.Run(Impulse(6 * sec, 100), l, r, p);
      tail[k] = Energy(l, 3 * sec / 4, 5 * sec / 4);
      if (k == 1) {
        CHECK(Energy(l, 200, sec / 2) > 1e-4, "a tail after the hit (%g)", Energy(l, 200, sec / 2));
        double d = 0; for (int i = 200; i < sec; ++i) d += fabs(l[i] - r[i]);
        CHECK(d > 1.0, "left and right differ: a stereo plate (%g)", d);
        CHECK(Energy(l, 5 * sec, 6 * sec) < Energy(l, sec / 4, sec / 2) * 1e-3, "it dies away");
      }
    }
    CHECK(tail[0] < tail[1] && tail[1] < tail[2], "more decay, a longer tail (%g %g %g)", tail[0], tail[1], tail[2]); }

  // ---- 4. Decay 100, Size swept, Tone at both ends, loud noise for 20 s: stays finite and bounded
  { Rig a; fx::Params p; p.rv_mix = 100; p.rv_decay = 100; p.rv_tone = 100; p.level = 100;
    fx::Live lv; std::vector<float> l(kBlock), r(kBlock); bool ok = true; float top = 0.f; srand(9);
    for (int b = 0; b < 20 * sec / kBlock; ++b) {
      p.rv_size = (b / 300) % 2 ? 0 : 100; p.rv_tone = (b / 700) % 2 ? 0 : 100;
      for (int i = 0; i < kBlock; ++i) l[i] = r[i] = b < 2 * sec / kBlock ? (rand() % 2001 - 1000) * 0.001f : 0.f;
      a.core.Process(l.data(), r.data(), kBlock, p, lv);
      for (int i = 0; i < kBlock; ++i) { ok &= std::isfinite(l[i]) && std::isfinite(r[i]); top = fmaxf(top, fmaxf(fabsf(l[i]), fabsf(r[i]))); }
    }
    CHECK(ok && top <= 1.f, "stays finite and within full scale (peak %g)", top); }

  // ---- 5. the low cut on the send: a 50 Hz tone hardly reaches the plate, 1 kHz does
  { auto wet = [&](float hz) { Rig a; fx::Params p; p.rv_mix = 80; p.rv_decay = 50;
      std::vector<float> in(sec); for (int i = 0; i < sec / 2; ++i) in[i] = 0.5f * sinf(6.2831853f * hz * i / kSr);
      std::vector<float> l, r; a.Run(in, l, r, p); return Energy(l, sec / 2 + 200, sec); };
    const double lo = wet(50.f), hi = wet(1000.f);
    CHECK(lo < hi * 0.1, "the kick stays dry: 50 Hz tail %g vs 1 kHz %g", lo, hi); }

  // ---- 6. pre-delay on the beat: 1/16 at 120 BPM = 0.125 s before the plate answers
  { int on[4];
    for (int k = 0; k < 4; ++k) { Rig a; fx::Params p; p.rv_mix = 80; p.rv_pre = k;
      std::vector<float> l, r; a.Run(Impulse(sec, 100), l, r, p); on[k] = FirstOver(l, 102, 1e-4f) - 100; }
    const int q16 = (int)(0.125f * kSr);
    CHECK(on[3] >= q16 && on[3] < q16 + 500 && on[2] >= q16 / 2 && on[2] < q16 / 2 + 500 && on[0] < 500 && on[1] > on[0] && on[2] > on[1],
          "pre-delay OFF %d, 1/64 %d, 1/32 %d, 1/16 %d samples", on[0], on[1], on[2], on[3]); }

  // ---- 7. the gate: open on a hit for its length (1/8 at 120 BPM = 0.25 s), then shut fast
  { Rig a; fx::Params p; p.rv_mix = 80; p.rv_decay = 95; p.rv_gate = 2;
    std::vector<float> l, r; std::vector<float> in = Impulse(2 * sec, 100, 0.9f); a.Run(in, l, r, p);
    const int g = (int)(0.25f * kSr);
    CHECK(Energy(l, 300, 100 + g - 500) > 1e-4, "open after the hit");
    CHECK(Energy(l, 100 + g + (int)(0.010f * kSr), 100 + g + sec / 2) < 1e-9, "shut 10 ms after 1/8 (%g)", Energy(l, 100 + g + (int)(0.010f * kSr), 100 + g + sec / 2));
    Rig b; p.rv_gate = 0; b.Run(in, l, r, p);
    CHECK(Energy(l, 100 + g + (int)(0.010f * kSr), 100 + g + sec / 2) > 1e-5, "without the gate the tail goes on");
    // a second hit opens it again
    Rig c; p.rv_gate = 1; in = Impulse(2 * sec, 100, 0.9f); in[sec] = 0.9f; c.Run(in, l, r, p);
    CHECK(Energy(l, sec + 100, sec + (int)(0.1f * kSr)) > 1e-6, "the next hit opens it again"); }

  // ---- 8. a tail rings out when the mix comes down; then the plate stops and wipes itself
  { Rig a; fx::Params p; p.rv_mix = 70; p.rv_decay = 70; fx::Live lv;
    std::vector<float> l(kBlock), r(kBlock);
    auto block = [&](float hit) { for (int i = 0; i < kBlock; ++i) l[i] = r[i] = i == 0 ? hit : 0.f; a.core.Process(l.data(), r.data(), kBlock, p, lv);
      double e = 0; for (int i = 0; i < kBlock; ++i) e += (double)l[i] * l[i]; return e; };
    for (int b = 0; b < 20; ++b) block(0.f);            // the send glides up first
    block(0.8f); for (int b = 0; b < 20; ++b) block(0.f);
    p.rv_mix = 0;
    double after = 0; for (int b = 0; b < 40; ++b) after += block(0.f);
    CHECK(after > 1e-5, "Mix to 0: the tail rings out (%g)", after);
    for (int b = 0; b < 30 * sec / kBlock; ++b) block(0.f);
    CHECK(block(0.f) == 0.0, "silent again");
    p.rv_mix = 70; double fresh = block(0.f) + block(0.f);
    CHECK(fresh == 0.0, "back on: nothing left over from before (%g)", fresh); }

  // ---- 9. Space(): PLATE grows from a splash to a long tail, GATED steps, Room
  { fx::Params b; b.rv_mix = 10; b.rv_decay = 40;
    fx::Params s = fx::Space(b, -5); CHECK(s.rv_decay < 25 && s.rv_mix > 10 && s.rv_mix < 20, "PLATE 5%%: splash (decay %d, mix %d)", s.rv_decay, s.rv_mix);
    s = fx::Space(b, -100); CHECK(s.rv_decay == 92 && s.rv_mix == 55, "PLATE 100%%: decay 92, mix 55");
    b.rv_decay = 97; b.rv_mix = 80; s = fx::Space(b, -100); CHECK(s.rv_decay == 97 && s.rv_mix == 80, "a longer, wetter FX page stays");
    bool up = true; int last = -1; for (int m = 1; m <= 100; ++m) { const int d = fx::Space(fx::Params(), -m).rv_decay; up &= d >= last; last = d; }
    CHECK(up, "PLATE decay only grows with the fader");
    for (int z = 1; z <= 5; ++z) { s = fx::Space(fx::Params(), fx::kGateAt[z]); CHECK(s.rv_gate == z && s.rv_decay >= 85 && s.rv_mix >= 50, "GATED click %d", z); }
    CHECK(fx::SpaceStep(0, 1) == 20 && fx::SpaceStep(20, 1) == 40 && fx::SpaceStep(100, 1) == 100 && fx::SpaceStep(20, -1) == 0, "GATED clicks: 20 40 .. 100");
    CHECK(fx::SpaceStep(0, -1) == -5 && fx::SpaceStep(-40, -1) == -42, "PLATE moves like Morph (5 %%, then 2 %%)");
    CHECK(fx::SpaceSnap(-33) == -33 && fx::SpaceSnap(64) == 60 && fx::SpaceSnap(71) == 80 && fx::SpaceSnap(5) == 0, "CV snap: PLATE any, GATED the nearest click");
    fx::Room r = fx::RandomRoom(3); s = fx::Space(fx::Params(), 0, r);
    CHECK(s.rv_size == r.size && s.rv_tone == r.tone && r.size >= 30 && r.size <= 100 && r.tone >= 20 && r.tone <= 80, "Room sets size and tone, even at CLEAN"); }

  // ---- 10. the echo feeds the plate (the hit comes once the send and the mix have glided up)
  { Rig a, b; fx::Params p; p.rv_mix = 60; p.send = 100; p.echo_level = 0; p.feedback = 0;
    std::vector<float> la, ra, lb, rb; a.Run(Impulse(3 * sec, sec), la, ra, p);
    p.echo_level = 100; b.Run(Impulse(3 * sec, sec), lb, rb, p);
    const int from = sec + (int)(0.5f * kSr);           // after the echo (dotted 1/8 at 120 BPM = 0.375 s)
    CHECK(Energy(lb, from, 3 * sec) > Energy(la, from, 3 * sec) * 1.2, "an audible echo goes into the reverb too (%g vs %g)", Energy(lb, from, 3 * sec), Energy(la, from, 3 * sec)); }

  // ---- 11. processor time (PC; the module's is measured on the module)
  { Rig a; fx::Params p; std::vector<float> in(10 * sec); srand(5); for (auto &v : in) v = (rand() % 2001 - 1000) * 0.0005f;
    std::vector<float> l, r;
    auto t0 = std::chrono::steady_clock::now(); a.Run(in, l, r, p);
    auto t1 = std::chrono::steady_clock::now(); p.rv_mix = 50; p.rv_pre = 3; Rig b; b.Run(in, l, r, p);
    auto t2 = std::chrono::steady_clock::now();
    const double base = std::chrono::duration<double>(t1 - t0).count(), with = std::chrono::duration<double>(t2 - t1).count();
    printf("PC time for 10 s of audio: %.1f ms without the reverb, %.1f ms with it\n", base * 1e3, with * 1e3);
    CHECK(with < 1.0, "the plate is cheap enough to time on a PC: under 2 us a sample, sanitizers and all"); }

  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails;
}
