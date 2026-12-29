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
  explicit Rig(bool with_echo = true, float rep_s = 0.52f) : echo((int)(kSr * 0.75f)), rep((int)(kSr * rep_s) * 2) {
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
  const float beats[8] = { 1.f, 0.5f, 0.25f, 0.125f, 0.5f, 1.f, 2.f, 4.f };   // v8.2: R1/8 R1/4 R1/2 R1 bar
  bool zones = fx::StutterZone(0) == 0;
  int pos = 0;
  for (int z = 1; z <= 8; ++z) {
    pos = fx::GlitchStep(pos, 1);                        // one click, one step
    const fx::Params g = fx::Glitch(d, pos);
    zones = zones && fx::StutterZone(pos) == z && g.stutter == beats[z - 1] && g.stutter_rev == (z > 4);
  }
  Check(zones && pos == 100 && fx::GlitchStep(100, 1) == 100, "STUTTER: eight steps up, mirrored from halfway");
  for (int z = 7; z >= 0; --z) { pos = fx::GlitchStep(pos, -1); zones = zones && fx::StutterZone(pos) == z; }
  Check(zones && pos == 0 && fx::GlitchStep(0, -1) == -5 && fx::GlitchStep(-5, 1) == 0 && fx::GlitchStep(-40, -1) == -42,
        "steps back to clean; CRUSH keeps its fine clicks");
  // stacking: both sets reach the sound
  const fx::Params s = fx::Glitch(fx::Morph(d, -100), -100);
  Check(s.filter == -92 && s.drive == 100 && s.crush == 1000, "stacks on DARK");

  // STUTTER: loops the last hit, in time
  for (int m : { 12, 25, 38, 50, 62, 75, 88, 100 }) {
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
    run(fx::Glitch(d, 12), 200);
    const bool started = rig.core.looping();
    run(fx::Glitch(d, 50), 300);          // down to 1/32 ...
    run(fx::Glitch(d, 75), 300);          // ... and the full 1/4, reversed, is still there
    Check(started && rig.core.looping() && rig.core.loop_length() == 22059, "busy drums: 1/4 starts and comes back");
  }
  // start straight in at 1/32, then open up to 1/4
  {
    Rig rig(false); rig.Run(d, 600);
    rig.Run(fx::Glitch(d, 50), 400);
    rig.Run(fx::Glitch(d, 75), 800);
    Check(rig.core.loop_length() == 22059, "starting short still opens to the full beat");
  }
  // v8.2 long reverse: R1/2 and R1 bar reverse the newest audio, at once (PSRAM: a 2 s buffer)
  {
    Rig rig(false, 2.0f); rig.Run(d, 1400);                       // 4 s of drums in the buffer
    rig.Run(fx::Glitch(d, 88), 3);
    Check(rig.core.looping() && rig.core.loop_reversed() && rig.core.loop_length() == fx::FitSamples(1.0f, kSr, (int)(kSr * 2.f)),
          "R1/2: a 1 s reverse starts within 3 blocks");
    Rig bar(false, 2.0f); bar.Run(d, 1400); bar.Run(fx::Glitch(d, 100), 3);
    Check(bar.core.looping() && bar.core.loop_length() == fx::FitSamples(2.0f, kSr, (int)(kSr * 2.f)), "R1 bar: 2 s at 120 BPM");
    // stepped up from the forward side: the long reverse takes over from the held hit
    Rig up(false, 2.0f); up.Run(d, 1400);
    for (int m : { 12, 25, 38, 50, 62, 75, 88, 100 }) up.Run(fx::Glitch(d, m), 60);
    up.Run(fx::Glitch(d, 100), 1000);
    Check(up.core.looping() && up.core.loop_reversed() && up.core.loop_length() == fx::FitSamples(2.0f, kSr, (int)(kSr * 2.f)),
          "stepped up to R1 bar: plays the full bar");
    // without PSRAM a bar is halved until it fits (0.52 s: a 1/4 at 120 BPM)
    Rig small(false); small.Run(d, 600); small.Run(fx::Glitch(d, 100), 400);
    Check(small.core.loop_length() == fx::FitSamples(2.0f, kSr, (int)small.rep.size() / 2), "R1 bar without PSRAM: halved to fit");
    up.Run(d, 10);
    Check(!up.core.looping(), "back to clean");
  }
  // v8.2 Chop: PING-PONG turns round every loop, JUMP stays on its grid
  {
    Check(fx::ChopStep(0, 1) == 25 && fx::ChopStep(25, 1) == 50 && fx::ChopStep(100, 1) == 100 && fx::ChopStep(0, -1) == -25
          && fx::ChopStep(-100, -1) == -100 && fx::ChopStep(-25, 1) == 0 && fx::ChopStep(25, -1) == 0, "Chop: four steps a side");
    Check(fx::Chop(d, 0).chop_pong == 0 && fx::Chop(d, -50).chop_pong == 2 && fx::Chop(d, 75).chop_jump == 3
          && fx::Chop(d, -50).stutter == 0.f, "Chop sets only its own fields");
    // PING-PONG alone: holds the hit at 1/8 (step 2), the direction flips at each seam
    Rig rig(false); rig.Run(d, 600);
    const fx::Params pp = fx::Chop(d, -50);
    int flips = 0, seams = 0; bool last = false, first = true, len_ok = true;
    for (int b = 0; b < 600; ++b) {
      rig.Run(pp, 1);
      if (!rig.core.looping()) continue;
      len_ok = len_ok && rig.core.loop_length() == 4 * fx::FitSamples(0.0625f, kSr, (int)rig.rep.size() / 16);
      if (!first && rig.core.loop_reversed() != last) ++flips;
      if (first) first = false;
      last = rig.core.loop_reversed();
      ++seams;
    }
    const int unit = fx::FitSamples(0.0625f, kSr, (int)rig.rep.size() / 16);
    const int loops = 600 * 128 / (4 * unit);
    Check(len_ok && flips >= loops - 3 && flips <= loops + 1, "PING-PONG alone: 1/8 loops, every one turns round");
    // PING-PONG on STUTTER 1/16: STUTTER's length, turning round
    Rig st(false); st.Run(d, 600);
    const fx::Params ps = fx::Chop(fx::Glitch(d, 38), -25);
    flips = 0; first = true; len_ok = true;
    for (int b = 0; b < 400; ++b) {
      st.Run(ps, 1);
      if (!st.core.looping()) continue;
      len_ok = len_ok && st.core.loop_length() == fx::FitSamples(0.5f * 0.25f, kSr, (int)st.rep.size() / 2);
      if (!first && st.core.loop_reversed() != last) ++flips;
      first = false; last = st.core.loop_reversed();
    }
    const int sloops = 400 * 128 / fx::FitSamples(0.5f * 0.25f, kSr, (int)st.rep.size() / 2);
    Check(len_ok && flips >= sloops - 2 && flips <= sloops + 1, "PING-PONG shapes STUTTER's 1/16 loop, turning round each time");
    // JUMP 100 %: lengths are 1/32 to 1/4 and each loop starts on its own grid
    Rig j(false); j.Run(d, 600);
    const fx::Params pj = fx::Chop(d, 100);
    int prev_len = 0, jumps = 0; bool grid = true, sizes = true, both = false, fwd = false;
    for (int b = 0; b < 4000; ++b) {
      j.Run(pj, 1);
      if (!j.core.looping()) continue;
      const int L = j.core.loop_length();
      if (L != prev_len) { ++jumps; prev_len = L; }
      int k = -1; for (int q = 0; q < 4; ++q) if (L == (unit << q)) k = q;
      sizes = sizes && k >= 0;
      if (k >= 0) grid = grid && j.core.chop_start() % (1 << k) == 0;   // this loop began on its own grid
      if (j.core.loop_reversed()) both = true; else fwd = true;
    }
    Check(sizes && jumps > 20 && both && fwd, "JUMP: only 1/32 .. 1/4, both directions, and it jumps");
    Check(grid, "JUMP: every loop starts on its own grid");
    // JUMP 25 % jumps far less often than 100 %
    Rig j2(false); j2.Run(d, 600); int jumps2 = 0; prev_len = 0;
    for (int b = 0; b < 4000; ++b) { j2.Run(fx::Chop(d, 25), 1); if (j2.core.looping() && j2.core.loop_length() != prev_len) { ++jumps2; prev_len = j2.core.loop_length(); } }
    Check(jumps2 * 2 < jumps, "JUMP 25 % jumps less");
    j.Run(d, 20);
    Check(!j.core.looping(), "Chop back to clean lets go");
    // random abuse of all three sets together: bounded
    Rig a(true); bool fine = true;
    for (uint32_t k = 1; k < 400; ++k) {
      fx::ChopStyle cs; cs.seed = k * 77u;
      const int c = fx::kChopAt[k % 5] * ((k & 1) ? 1 : -1), g = fx::kStutterAt[k % 9];
      a.Run(fx::Chop(fx::Glitch(fx::Morph(d, (int)(k % 201) - 100), g), c, cs), 7);
      fine = fine && a.finite && a.peak <= 1.f;
      a.live.beat_s = 0.2f + (k % 13) * 0.1f;
    }
    Check(fine, "all three sets stacked, random tempo: bounded");
  }
  // no hits (a steady tone) still stutters
  { Rig rig; rig.Run(d, 600, false); rig.Run(fx::Glitch(d, 38), 100, false); Check(rig.core.looping(), "steady sound stutters too"); }
  // the repeat gate still works by itself and wins over STUTTER
  { Rig rig; rig.Run(d, 600); rig.live.repeating = true; rig.Run(fx::Glitch(d, 50), 100); Check(rig.core.looping(), "repeat gate still works"); }

  // CRUSH: the echo only arrives at the top
  const fx::Params e80 = fx::Glitch(d, -80), e100 = fx::Glitch(d, -100);
  Check(e80.send == d.send && e80.feedback == d.feedback && e100.send == 40 && e100.feedback == 65,
        "CRUSH: echo comes in above 80 %");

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
      m = fx::GlitchStep(m, step < 40 ? -1 : 1);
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
    in = in && g.rate >= 8 && g.rate <= 24 && g.bits >= 4 && g.bits <= 8 && g.reso >= 50 && g.reso <= 85;
  }
  Check(in, "random stays in limits");
  puts(bad ? "FAILED" : "ALL PASSED");
  return bad;
}
