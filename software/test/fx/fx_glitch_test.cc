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
  Check(s.filter == -85 && s.drive == 100 && s.crush == 1000, "stacks on DARK (v8.3: DARK 100 % is -85)");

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
  // v8.3 R1 bar right after a loop: it starts short and grows to the whole bar (was stuck short)
  {
    Rig rig(false, 2.0f); rig.Run(d, 1400);
    rig.Run(fx::Glitch(d, 100), 400); rig.Run(d, 20);                 // a loop, then clean: the memory starts again
    Check(!rig.core.looping(), "R1 bar let go");
    rig.Run(d, 21);                                                    // 0.06 s of CLEAN
    const int bar = fx::FitSamples(2.0f, kSr, (int)(kSr * 2.f));
    int first = 0, grew = 0, at = -1, last = 0; bool fwd = false;
    for (int b2 = 0; b2 < 1400; ++b2) {
      rig.Run(fx::Glitch(d, 100), 1);
      if (!rig.core.looping()) continue;
      const int L = rig.core.loop_length();
      if (!first) first = L;
      if (L > last) { ++grew; last = L; }
      if (L == bar && at < 0) at = b2;
      fwd = fwd || !rig.core.loop_reversed();
    }
    printf("     R1 bar after a loop: first %d, full %d samples after %d blocks, %d lengths\n", first, bar, at, grew);
    Check(first < bar && at >= 0 && at * 128 < 2 * 2 * 22059 * 2 && grew >= 2 && !fwd, "R1 bar after a loop grows to the full bar within 2 bars, always reversed");
  }
  // v8.3 Chop: PING-PONG five steps a side, JUMP six
  {
    Check(fx::ChopStep(0, 1) == 17 && fx::ChopStep(17, 1) == 33 && fx::ChopStep(100, 1) == 100 && fx::ChopStep(0, -1) == -20
          && fx::ChopStep(-100, -1) == -100 && fx::ChopStep(-20, 1) == 0 && fx::ChopStep(17, -1) == 0 && fx::ChopStep(-80, -1) == -100,
          "Chop: PING-PONG 5 steps, JUMP 6 steps");
    bool zones = true;
    for (int z = 1; z <= 5; ++z) zones = zones && fx::ChopZone(-fx::kPongAt[z]) == z;
    for (int z = 1; z <= 6; ++z) zones = zones && fx::ChopZone(fx::kJumpAt[z]) == z;
    Check(zones && fx::PongUnits(1) == 32 && fx::PongUnits(5) == 2 && fx::JumpLo(1) == 1 && fx::JumpHi(5) == 32 && fx::JumpLo(6) == 1
          && fx::JumpHi(6) == 32 && fx::PongTurn(1) == 1 && fx::PongTurn(5) == 16, "zones, lengths and turns");
    Check(fx::Chop(d, 0).chop_pong == 0 && fx::Chop(d, -40).chop_pong == 2 && fx::Chop(d, 67).chop_jump == 4
          && fx::Chop(d, -40).stutter == 0.f, "Chop sets only its own fields");
    Check(fx::GlitchSnap(30) == 25 && fx::GlitchSnap(-33) == -33 && fx::GlitchSnap(5) == 0 && fx::ChopSnap(-31) == -40
          && fx::ChopSnap(9) == 17 && fx::ChopSnap(8) == 0 && fx::ChopSnap(150) == 100, "CV snaps to the nearest click");
    const int unit = fx::FitSamples(0.0625f, kSr, (int)(kSr * 0.52f) / 8);
    // PING-PONG alone, 1/8 (step 4): holds a hit, every seam turns round
    Rig rig(false); rig.Run(d, 600);
    const fx::Params pp = fx::Chop(d, -80);
    int flips = 0; bool last = false, first = true, len_ok = true;
    for (int b2 = 0; b2 < 600; ++b2) {
      rig.Run(pp, 1);
      if (!rig.core.looping()) continue;
      len_ok = len_ok && rig.core.loop_length() == 4 * unit;
      if (!first && rig.core.loop_reversed() != last) ++flips;
      first = false; last = rig.core.loop_reversed();
    }
    const int loops = 600 * 128 / (4 * unit);
    Check(len_ok && flips >= loops - 4 && flips <= loops + 1, "PING-PONG alone at 1/8: every loop turns round");
    // PING-PONG alone, 1 bar (step 1, 2 s memory): starts within a beat, grows from the hit to the whole bar
    Rig bar(false, 2.0f); bar.Run(d, 1400);
    const int u2 = fx::FitSamples(0.0625f, kSr, (int)(kSr * 2.f) / 8);
    int seen = 0, start = -1; bool only = true;
    for (int b2 = 0; b2 < 1600; ++b2) {
      bar.Run(fx::Chop(d, -20), 1);
      if (!bar.core.looping()) continue;
      if (start < 0) start = b2;
      const int L = bar.core.loop_length();
      only = only && (L == 8 * u2 || L == 16 * u2 || L == 32 * u2);
      seen |= L == 8 * u2 ? 1 : (L == 16 * u2 ? 2 : (L == 32 * u2 ? 4 : 0));
    }
    printf("     PONG 1BAR: starts after %d blocks, lengths seen %x\n", start, seen);
    Check(start >= 0 && start * 128 <= 2 * 22059 && only && seen == 7, "PONG 1BAR: a beat, two beats, then the bar");
    // never on silence: Chop alone waits for a hit
    Rig quiet(false); 
    { std::vector<float> o; for (int b2 = 0; b2 < 400; ++b2) { float l[128] = {0}, r[128] = {0}; quiet.core.Process(l, r, 128, fx::Chop(d, -60), quiet.live); } }
    Check(!quiet.core.looping(), "Chop alone on silence: waits");
    { float l[128], r[128]; bool went = false;
      for (int b2 = 0; b2 < 200 && !went; ++b2) {
        for (int i = 0; i < 128; ++i) l[i] = r[i] = (b2 == 10 && i < 64) ? 0.7f * sinf(0.3f * i) : 0.f;
        quiet.core.Process(l, r, 128, fx::Chop(d, -60), quiet.live);
        went = quiet.core.looping();
      }
      Check(went, "... and starts once a hit comes"); }
    // the loudest hit of the last beat, not the last one: loud at 0, quiet at 0.25 s, Chop at 0.4 s
    {
      Rig lh(false); lh.Run(d, 0);
      auto hit = [](long i, float amp) { const float t = i / kSr; return t < 0.f ? 0.f : amp * expf(-t * 40.f) * sinf(6.2831853f * 150.f * t); };
      float peak = 0.f; long n = 0;
      for (int b2 = 0; b2 < 700; ++b2) {
        float l[128], r[128];
        for (int i = 0; i < 128; ++i, ++n) {
          const long t0 = (long)(kSr * 1.0f), t1 = t0 + (long)(kSr * 0.25f);
          l[i] = r[i] = (n >= t0 && n < t1 ? hit(n - t0, 0.9f) : 0.f) + (n >= t1 ? hit(n - t1, 0.3f) : 0.f);
        }
        const bool on = n > (long)(kSr * 1.4f);
        lh.core.Process(l, r, 128, on ? fx::Chop(d, -100) : d, lh.live);
        if (lh.core.looping()) for (int i = 0; i < 128; ++i) peak = fmaxf(peak, fabsf(l[i]));
      }
      printf("     loudest-hit loop peak %.3f\n", peak);
      Check(peak > 0.6f, "Chop alone holds the loudest hit of the last beat");
    }
    // PING-PONG over STUTTER 1/16, step 3: STUTTER's length, turned round every 4 repeats
    Rig st(false); st.Run(d, 600);
    const fx::Params ps = fx::Chop(fx::Glitch(d, 38), -60);
    const int sl = fx::FitSamples(0.5f * 0.25f, kSr, (int)st.rep.size() / 2);
    int runs = 0, wrong = 0, prev_start = -1, loops_in_run = 0; long looped = 0; first = true; len_ok = true;
    for (int b2 = 0; b2 < 2400; ++b2) {
      st.Run(ps, 1);
      if (!st.core.looping()) continue;
      looped += 128;
      len_ok = len_ok && st.core.loop_length() == sl;
      const int cs = st.core.chop_start();
      if (cs != prev_start) { ++loops_in_run; prev_start = cs; }           // a new loop began
      if (!first && st.core.loop_reversed() != last) { if (runs++ && loops_in_run != 4) ++wrong; loops_in_run = 0; }
      first = false; last = st.core.loop_reversed();
    }
    printf("     PONG /4 over STUTTER: %d turns in %ld loops, %d not after 4\n", runs, looped / sl, wrong);
    Check(len_ok && runs >= 10 && wrong == 0, "PONG /4 shapes STUTTER's 1/16 loop, turning every 4 repeats");
    // JUMP: lengths from the click's band, each loop on its own grid, both directions
    for (int z : { 1, 3, 6 }) {
      Rig j(false, 2.0f); j.Run(d, 1400);
      const int uj = fx::FitSamples(0.0625f, kSr, (int)(kSr * 2.f) / 8);
      int prev_len = 0, jumps = 0; bool grid = true, sizes = true, both = false, fwd = false;
      for (int b2 = 0; b2 < 12000; ++b2) {
        j.Run(fx::Chop(d, fx::kJumpAt[z]), 1);
        if (!j.core.looping()) continue;
        const int L = j.core.loop_length();
        if (L != prev_len) { ++jumps; prev_len = L; }
        int k = -1; for (int q = 0; q < 6; ++q) if (L == (uj << q)) k = q;
        sizes = sizes && k >= 0 && (1 << k) >= fx::JumpLo(z) && (1 << k) <= fx::JumpHi(z);
        if (k >= 0) grid = grid && j.core.chop_start() % (1 << k) == 0;
        if (j.core.loop_reversed()) both = true; else fwd = true;
      }
      printf("     JUMP step %d: %d length changes (sizes %d grid %d both %d)\n", z, jumps, sizes, grid, both && fwd);
      Check(sizes && jumps > 20 && both && fwd && grid, z == 1 ? "JUMP 32-16: 1/32 and 1/16 only, on the grid, both ways"
            : (z == 3 ? "JUMP 8-4: 1/8 and 1/4 only, on the grid, both ways" : "JUMP ANY: 1/32 .. 1 bar, on the grid, both ways"));
      j.Run(d, 20);
      Check(!j.core.looping(), "Chop back to clean lets go");
    }
    // random abuse of all three sets together: bounded
    Rig a(true); bool fine = true;
    for (uint32_t k = 1; k < 400; ++k) {
      fx::ChopStyle cs; cs.seed = k * 77u;
      const int c = (k & 1) ? fx::kJumpAt[k % 7] : -fx::kPongAt[k % 6], g = fx::kStutterAt[k % 9];
      fx::Params p = fx::Chop(fx::Glitch(fx::Morph(d, (int)(k % 201) - 100), g), c, cs);
      p.clean_kick = (k % 3) == 0;
      a.Run(p, 7);
      fine = fine && a.finite && a.peak <= 1.f;
      a.live.beat_s = 0.2f + (k % 13) * 0.1f;
    }
    Check(fine, "all three sets stacked, random tempo, Clean kick on and off: bounded");
  }
  // v8.3 Clean kick: the lows pass CRUSH untouched (a kick's tail no longer drops below the bits),
  // off is exactly the old CRUSH
  {
    auto kick = [](long i) { const float t = (float)(i % (long)(kSr / 2)) / kSr; return 0.6f * expf(-t * 7.f) * sinf(6.2831853f * 50.f * t); };
    auto measure = [&](bool on) {
      Rig r(false); fx::Params p = fx::Glitch(d, -100); p.clean_kick = on;
      float li[2] = {0, 0}, lo[2] = {0, 0}, err = 0.f, ref = 0.f; long n = 0;
      const float c = 1.f - expf(-6.2831853f * 120.f / kSr);
      for (int b2 = 0; b2 < 1400; ++b2) {
        float l[128], rr[128], in[128];
        for (int i = 0; i < 128; ++i, ++n) in[i] = l[i] = rr[i] = kick(n);
        r.core.Process(l, rr, 128, p, r.live);
        for (int i = 0; i < 128; ++i) {                 // both through the same 120 Hz low-pass: the kick's body
          li[0] += (in[i] - li[0]) * c; li[1] += (li[0] - li[1]) * c;
          lo[0] += (l[i] - lo[0]) * c; lo[1] += (lo[0] - lo[1]) * c;
          if (b2 > 700) { err += fabsf(lo[1] - li[1]); ref += fabsf(li[1]); }
        }
      }
      return err / ref;
    };
    const float k_on = measure(true), k_off = measure(false);
    printf("     CRUSH 100 on a 50 Hz kick, error in the body: off %.3f, Clean kick %.3f\n", k_off, k_on);
    Check(k_on < 0.5f * k_off, "Clean kick: the kick's body comes through CRUSH much cleaner");
    Rig x(false), y(false); fx::Params p1 = fx::Glitch(d, -60), p2 = p1; p2.clean_kick = false;
    Check(MaxDiff(x.Run(p1, 300), y.Run(p2, 300)) == 0.f, "Clean kick off: exactly the old CRUSH");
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
