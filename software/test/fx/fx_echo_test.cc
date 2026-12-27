// g++ -std=c++17 -O2 -Wall -Wextra -fsanitize=address,undefined -I../../src fx_echo_test.cc -o t && ./t
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "fx/FX_DSP.h"
#include "fx/FX_Clock.h"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

struct Rig {
  float sr;
  std::vector<int16_t> echo, rep;
  fx::Core c;
  explicit Rig(float s) : sr(s), echo((int)(s * 0.75f)), rep((int)(s * 0.5f) * 2) {
    c.Init(s);
    c.SetBuffers(echo.data(), (int)echo.size(), rep.data(), (int)rep.size() / 2);
    c.Reset();
  }
  // run a mono signal through in 128-sample blocks
  std::vector<float> Run(const std::vector<float> &in, const fx::Params &p, const fx::Live &lv) {
    std::vector<float> out;
    for (size_t at = 0; at < in.size(); at += 128) {
      float l[128], r[128];
      for (int i = 0; i < 128; ++i) l[i] = r[i] = at + i < in.size() ? in[at + i] : 0.f;
      c.Process(l, r, 128, p, lv);
      for (int i = 0; i < 128 && at + i < in.size(); ++i) out.push_back(l[i]);
    }
    return out;
  }
};

static float Peak(const std::vector<float> &v, size_t a, size_t b) {
  float m = 0; for (size_t i = a; i < b && i < v.size(); ++i) m = fmaxf(m, fabsf(v[i])); return m;
}

int main() {
  for (float sr : { 44100.f, 48000.f }) {
    fx::Live lv; lv.beat_s = 60.f / 130.f;                 // 130 BPM
    fx::Params p;

    // echo arrives exactly on the note value
    for (int div = 0; div < fx::kEchoDivs; ++div) {
      Rig g(sr); p = fx::Params(); p.echo_div = div; p.send = 100;
      std::vector<float> in((size_t)sr, 0.f);
      g.Run(std::vector<float>(4096, 0.f), p, lv);         // let the send settle
      for (int i = 0; i < 20; ++i) in[i] = 0.8f;
      auto out = g.Run(in, p, lv);
      const int want = (int)(lv.beat_s * fx::kEchoBeats[div] * sr + 0.5f);
      size_t first = 0; for (size_t i = 100; i < out.size(); ++i) if (fabsf(out[i]) > 0.05f) { first = i; break; }
      CHECK(abs((int)first - want) <= 2, "div %d echo at %zu, wanted %d", div, first, want);
    }

    // no send, no throw: the input comes out untouched
    {
      Rig g(sr); p = fx::Params();
      std::vector<float> in(20000); for (auto &x : in) x = (rand() % 1900 - 950) / 1000.f;
      auto out = g.Run(in, p, lv);
      bool same = true; for (size_t i = 0; i < in.size(); ++i) if (out[i] != in[i]) same = false;
      CHECK(same, "idle echo/repeat changed the signal");
    }

    // a throw only catches what played while it was held
    {
      Rig g(sr); p = fx::Params(); p.echo_div = 0; p.feedback = 0;
      std::vector<float> in((size_t)(sr / 4), 0.f); for (int i = 100; i < 200; ++i) in[i] = 0.5f;
      auto a = g.Run(in, p, lv);
      CHECK(Peak(a, 1000, a.size()) == 0.f, "echo without a throw");
      fx::Live t = lv; t.throwing = true;
      std::vector<float> burst((size_t)(sr / 20), 0.f); for (size_t i = 600; i < 900; ++i) burst[i] = 0.5f;
      g.Run(burst, p, t);
      auto b = g.Run(std::vector<float>((size_t)(sr / 4), 0.f), p, lv);
      CHECK(Peak(b, 0, b.size()) > 0.2f, "throw was not echoed");
    }

    // maximum feedback and level never run away, and the tail ends in true silence
    {
      Rig g(sr); p = fx::Params(); p.feedback = 95; p.send = 100; p.echo_level = 100;
      std::vector<float> in((size_t)sr * 4); for (size_t i = 0; i < in.size(); ++i) in[i] = (i / 200) & 1 ? 0.9f : -0.9f;
      auto out = g.Run(in, p, lv);
      CHECK(Peak(out, 0, out.size()) <= 1.0f, "over full scale");
      p.send = 0;
      g.Run(std::vector<float>((size_t)sr * 90, 0.f), p, lv);
      auto tail = g.Run(std::vector<float>((size_t)sr, 0.f), p, lv);
      CHECK(Peak(tail, 0, tail.size()) < 0.001f, "tail still %f", Peak(tail, 0, tail.size()));
    }

    // changing echo time while it rings must not click
    {
      Rig g(sr); p = fx::Params(); p.send = 60; p.feedback = 70;
      float prev = 0, jump = 0; long t = 0;
      for (int b = 0; b < 1500; ++b) {
        p.echo_div = (b / 150) % 4;
        float l[128], r[128];
        for (int i = 0; i < 128; ++i, ++t) l[i] = r[i] = 0.3f * sinf(6.2831853f * 100 * t / sr);
        g.c.Process(l, r, 128, p, lv);
        for (int i = 0; i < 128; ++i) { if (b) jump = fmaxf(jump, fabsf(l[i] - prev)); prev = l[i]; }
      }
      CHECK(jump < 0.06f, "echo time click %f", jump);
      printf("sr %.0f echo time change step %.4f\n", sr, jump);
    }

    // repeat: output loops the last slice, forwards and reversed, then lets go
    for (bool rev : { false, true }) {
      Rig g(sr); p = fx::Params(); p.repeat_div = 1; p.reverse = rev;
      const int len = (int)(lv.beat_s * 0.5f * sr + 0.5f);
      std::vector<float> in((size_t)sr); for (auto &x : in) x = (rand() % 1600 - 800) / 1000.f;
      g.Run(in, p, lv);
      const size_t used = ((in.size() + 127) / 128) * 128;  // silence pads the last block
      std::vector<float> all = in; all.resize(used, 0.f);
      fx::Live h = lv; h.repeating = true;
      auto out = g.Run(std::vector<float>(len * 4, 0.f), p, h);
      CHECK(g.c.looping(), "repeat did not start");
      float err = 0;
      for (int k = 1; k < 4; ++k)
        for (int i = 100; i < len - 100; ++i) {
          const float want = all[used - len + (rev ? len - 1 - i : i)];
          err = fmaxf(err, fabsf(out[(size_t)k * len + i] - want));
        }
      CHECK(err < 0.001f, "repeat rev=%d differs by %f", rev, err);
      auto after = g.Run(std::vector<float>(4096, 0.25f), p, lv);
      CHECK(!g.c.looping() && after.back() == 0.25f, "repeat did not release");
    }

    // press, release, length changes: no clicks on a smooth tone
    {
      Rig g(sr); p = fx::Params(); fx::Live h = lv;
      float prev = 0, jump = 0; long t = 0;
      for (int b = 0; b < 3000; ++b) {
        h.repeating = (b / 170) & 1; p.repeat_div = (b / 90) % 3; p.reverse = (b / 500) & 1;
        float l[128], r[128];
        for (int i = 0; i < 128; ++i, ++t) l[i] = r[i] = 0.3f * sinf(6.2831853f * 100 * t / sr);
        g.c.Process(l, r, 128, p, h);
        for (int i = 0; i < 128; ++i) { if (b) jump = fmaxf(jump, fabsf(l[i] - prev)); prev = l[i]; }
      }
      CHECK(jump < 0.03f, "repeat click %f", jump);
      printf("sr %.0f repeat largest step %.4f\n", sr, jump);
    }

    // random abuse with tiny and missing buffers
    for (int size : { 0, 40, 5000 }) {
      std::vector<int16_t> e(size), q(size * 2);
      fx::Core c; c.Init(sr); c.SetBuffers(size ? e.data() : nullptr, size, size ? q.data() : nullptr, size); c.Reset();
      bool ok = true;
      for (int b = 0; b < 6000; ++b) {
        p.filter = rand() % 201 - 100; p.reso = rand() % 101; p.level = rand() % 101;
        p.echo_div = rand() % 6 - 1; p.feedback = rand() % 120; p.send = rand() % 101; p.echo_level = rand() % 101;
        p.repeat_div = rand() % 5 - 1; p.reverse = rand() & 1; p.bypass = !(rand() % 20); p.mono = rand() & 1;
        fx::Live h; h.throwing = rand() & 1; h.repeating = rand() % 3 == 0; h.beat_s = 0.2f + (rand() % 1300) / 1000.f;
        float l[128], r[128]; const int n = 1 + rand() % 128;
        for (int i = 0; i < n; ++i) { l[i] = (rand() % 2001 - 1000) / 1000.f; r[i] = (rand() & 1) ? 1.f : -1.f; }
        c.Process(l, r, n, p, h);
        for (int i = 0; i < n; ++i) if (!(fabsf(l[i]) <= 1.f && fabsf(r[i]) <= 1.f)) ok = false;
      }
      CHECK(ok, "abuse, buffer %d", size);
    }
  }

  // clock: steady pulses, jitter, tempo change, loss of clock
  {
    fx::Clock k;
    CHECK(!k.external() && fabsf(k.BeatSeconds(120, 1) - 0.5f) < 1e-6f, "internal tempo");
    auto pulses = [&](int period, int count) { for (int n = 0; n < count; ++n) for (int i = 0; i < period; ++i) k.Tick(i == 0); };
    pulses(7692, 8);                                       // 130 BPM, 1 per beat
    CHECK(k.external() && fabsf(60.f / k.BeatSeconds(120, 1) - 130) < 0.2f, "130 bpm: %f", 60.f / k.BeatSeconds(120, 1));
    pulses(1923, 8);                                       // same tempo, 4 per beat
    CHECK(fabsf(60.f / k.BeatSeconds(120, 4) - 130) < 0.3f, "4ppqn: %f", 60.f / k.BeatSeconds(120, 4));
    pulses(5952, 3);                                       // jumps to 168
    CHECK(fabsf(60.f / k.BeatSeconds(120, 1) - 168) < 0.3f, "change: %f", 60.f / k.BeatSeconds(120, 1));
    for (int i = 0; i < 40000; ++i) k.Tick(false);
    CHECK(!k.external(), "did not fall back");
    k.Tick(true);
    CHECK(!k.external(), "one pulse is not a tempo");
  }
  printf(fails ? "%d FAILED\n" : "ALL PASSED\n", fails);
  return fails != 0;
}
