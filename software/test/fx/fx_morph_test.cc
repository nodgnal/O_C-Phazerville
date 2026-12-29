// Morph: g++ -std=c++17 -O2 -Wall -Wextra -fsanitize=address,undefined -I../../src fx_morph_test.cc
#include <cstdio>
#include <cstdlib>
#include <vector>
#define private public   // the noise level test reads the core's envelope
#include "fx/FX_DSP.h"
#undef private
static int bad = 0;
static void Check(bool ok, const char *what) { printf("%-4s %s\n", ok ? "ok" : "FAIL", what); if (!ok) ++bad; }
int main() {
  fx::Params d;
  const fx::Params z = fx::Morph(d, 0);
  Check(z.filter == d.filter && z.reso == d.reso && z.send == d.send && z.feedback == d.feedback, "0 % changes nothing");
  const fx::Params a = fx::Morph(d, -100), b = fx::Morph(d, 100);
  Check(a.filter == -92 && a.send == 80 && a.feedback == 86 && a.reso == 80 && a.drive == 100 && a.dark == 1000
        && a.noise == 0 && a.stutter == 0.f && a.level == 41, "DARK at 100 %");
  Check(b.filter == 68 && b.send == 80 && b.feedback == 86 && b.reso == 88 && b.drive == 45 && b.noise == 480
        && b.dark == 0 && b.stutter == 0.25f && b.level == 90, "LIFT at 100 %");
  const fx::Params q = fx::Morph(d, 70);
  Check(q.filter == 68 && q.noise == 0 && q.drive == 0 && q.level == 100 && fx::Morph(d, 40).filter == 51,
        "LIFT: filter arrives at 70 %, the push comes after");
  Check(fx::Morph(d, 78).noise == 0 && fx::Morph(d, 80).noise == 20 && fx::Morph(d, 90).noise == 120
        && fx::Morph(d, 96).noise == 240 && fx::Morph(d, 100).noise == 480 && fx::Morph(d, 90).drive > 0,
        "noise riser from 80 %% (v8.2 tuning), drive from 70");
  Check(fx::Morph(d, 78).stutter == 0.f && fx::Morph(d, 80).stutter == 0.5f && fx::Morph(d, 90).stutter == 0.25f
        && fx::Morph(d, 96).stutter == 0.125f && fx::Morph(d, 98).stutter == 0.125f && fx::Morph(d, 100).stutter == 0.25f,
        "roll: 1/8 at 80, 1/16 at 90, 1/32 at 96-98, 1/16 at 100 (v8.2 tuning)");
  {   // every click 70-100 % against the user's tuning sheet (FX page defaults)
    static const int dl[16] = { 49, 48, 46, 45, 44, 43, 43, 43, 43, 43, 43, 42, 42, 42, 41, 41 };
    static const int dr[16] = { 58, 59, 60, 60, 61, 62, 62, 63, 65, 67, 69, 72, 74, 75, 77, 80 };
    static const int lr[16] = { 64, 65, 66, 67, 68, 72, 74, 76, 76, 78, 80, 82, 82, 84, 86, 88 };
    static const int ln[16] = { 0, 0, 0, 0, 0, 20, 40, 60, 80, 100, 120, 140, 160, 240, 320, 480 };
    static const int ll[16] = { 100, 100, 99, 98, 97, 96, 95, 94, 93, 92, 91, 90, 90, 90, 90, 90 };
    static const int lf[16] = { 78, 78, 79, 79, 80, 81, 81, 82, 82, 83, 83, 84, 84, 85, 85, 86 };
    static const int ls[16] = { 64, 65, 66, 67, 68, 69, 70, 71, 73, 74, 75, 76, 77, 78, 79, 80 };
    static const int dd[16] = { 80, 81, 83, 84, 85, 87, 88, 89, 91, 92, 93, 95, 96, 97, 99, 100 };
    bool sheet = true;
    for (int i = 0; i < 16; ++i) {
      const fx::Params k = fx::Morph(d, -(70 + 2 * i)), u = fx::Morph(d, 70 + 2 * i);
      sheet = sheet && k.level == dl[i] && k.reso == dr[i] && k.drive == dd[i] && u.reso == lr[i] && u.noise == ln[i]
                    && u.level == ll[i] && u.feedback == lf[i] && u.send == ls[i] && k.send == ls[i];
    }
    Check(sheet, "every click 70-100 % matches the tuning sheet");
    fx::Params half; half.level = 50;
    Check(fx::Morph(half, -100).level == 20 && fx::Morph(half, 100).level == 45 && fx::Morph(d, 71).noise == fx::Morph(d, 70).noise,
          "tuned levels follow the FX page Level; an odd position uses the click below");
  }
  Check(fx::Glitch(fx::Morph(d, 100), 12).stutter == 1.f && fx::Glitch(fx::Morph(d, 100), -100).stutter == 0.25f,
        "STUTTER overrides the roll, CRUSH keeps it");
  fx::Params hot; hot.filter = -95; hot.feedback = 95; hot.send = 80; hot.reso = 90;
  const fx::Params h = fx::Morph(hot, -100);
  Check(h.filter == -95 && h.feedback == 95 && h.send == 80 && h.reso == 90, "never turns a setting back down");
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
      fx::Params sp = fx::Morph(d, lift ? m : -m, fl);
      sp.noise = 0;                              // noise is all sharp steps: leave it out of the click check
      core.Process(l, r, 128, sp, live);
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
    in = in && f.reso >= 40 && f.reso <= 88 && f.send >= 50 && f.send <= 90 && f.feedback >= 60 && f.feedback <= 88
            && f.echo_div >= 0 && f.echo_div < fx::kEchoDivs;
    varied = varied || f.send != fx::RandomFlavour(0).send;
  }
  Check(in && varied, "random stays in limits and varies");
  const fx::Flavour rf = fx::RandomFlavour(99);
  const fx::Params c = fx::Morph(d, 0, rf);
  Check(c.filter == d.filter && c.send == d.send && c.echo_div == d.echo_div, "random leaves clean alone");
  // worst case: a loud tone sitting on each end's resonance, with the hottest random flavour
  fx::Flavour max; max.reso = 88; max.send = 90; max.feedback = 88;
  for (int lift = 0; lift < 2; ++lift) {
    fx::Params p = fx::Morph(d, lift ? 100 : -100, max);
    p.stutter = 0.f;                             // the roll holds its hit on purpose
    const float hz = fx::CutoffHz((float)p.filter);
    fx::Core core; core.Init(sr);
    core.SetBuffers(echo.data(), (int)echo.size(), rep.data(), (int)rep.size() / 2);
    core.Reset();
    fx::Live live; live.throwing = live.repeating = false; live.beat_s = 0.5f;
    float l[128], r[128], peak = 0.f, tail = 0.f; long n = 0;
    for (int blk = 0; blk < 9000; ++blk) {
      for (int i = 0; i < 128; ++i, ++n) l[i] = r[i] = blk < 1000 ? 0.9f * sinf(6.2831853f * hz * n / sr) : 0.f;
      core.Process(l, r, 128, p, live);
      for (int i = 0; i < 128; ++i) { const float a = fabsf(l[i]); if (a > peak) peak = a; if (blk > 8900 && a > tail) tail = a; }
    }
    printf("     %s end, %.0f Hz: peak %.3f, tail after 22 s %.5f\n", lift ? "LIFT" : "DARK", hz, peak, tail);
    Check(peak <= 1.f && tail < 0.01f, "loud on the resonance: stays in range and dies away");
  }
  // the curve: never goes backwards, 40 % of the travel is 60 % of the change
  bool rising = fx::MorphCurve(0) == 0 && fx::MorphCurve(40) == 600 && fx::MorphCurve(100) == 1000;
  for (int m = 1; m <= 100; ++m) rising = rising && fx::MorphCurve(m) > fx::MorphCurve(m - 1);
  Check(rising, "curve rises all the way");
  int clicks = 0, back = 0, pos = 0;
  while (pos < 100) { pos = fx::MorphStep(pos, 1); ++clicks; }
  while (pos > 0) { pos = fx::MorphStep(pos, -1); ++back; }
  while (pos > -100) pos = fx::MorphStep(pos, -1);
  const bool bottom = pos == -100;
  while (pos < 0) pos = fx::MorphStep(pos, 1);
  Check(clicks == 38 && back == 38 && bottom && pos == 0, "38 clicks each way, lands on CLEAN and both ends");
  bool climbs = true;
  for (int m = 1, was = 0; m <= 100; ++m) { const int q = fx::Morph(d, -m).reso; climbs = climbs && q >= was; was = q; }
  Check(climbs && fx::Morph(d, -85).reso == 64 && fx::Morph(d, -40).reso == 48, "DARK resonance eased, never falls");
  bool same = true, level = true;
  for (float v = -1.f; v <= 1.f; v += 0.001f) {
    same = same && fx::Dirt(v, 0.f) == v;
    level = level && fabsf(fx::Dirt(v, 6.f)) <= 1.f;
  }
  Check(same && level && fabsf(fx::Dirt(0.5f, 6.f) - 0.5f) < 1e-6f, "dirt: off is exact, never over, half scale holds");
  // Y drop and back while echoes run: the echo must not tick when the old sound comes round
  {
    fx::Core core; core.Init(sr);
    core.SetBuffers(echo.data(), (int)echo.size(), rep.data(), (int)rep.size() / 2);
    core.Reset();
    fx::Live live; live.throwing = live.repeating = false; live.beat_s = 0.5f;
    float l[128], r[128], p1 = 0.f, p2 = 0.f, corner = 0.f; long n = 0;
    for (int blk = 0; blk < 1500; ++blk) {
      const int m = blk < 600 || (blk / 100) % 2 == 0 ? 100 : 0;
      for (int i = 0; i < 128; ++i, ++n) l[i] = r[i] = 0.5f * sinf(6.2831853f * 90.f * n / sr);
      core.Process(l, r, 128, fx::Morph(d, -m), live);
      for (int i = 0; i < 128; ++i) {
        const float c = fabsf(l[i] - 2.f * p1 + p2); p2 = p1; p1 = l[i];
        if (blk > 2 && c > corner) { corner = c; if (getenv("AT")) printf("corner %.4f blk %d i %d\n", c, blk, i); }
      }
    }
    printf("     drop and back with echo, sharpest corner %.4f\n", corner);
    Check(corner < 0.02f, "no tick in the echoes");
  }
  // out to DARK 100 % and back: the audio ends up identical to never having moved
  {
    auto render = [&](bool moved, float *last) {
      fx::Core core; core.Init(sr);                 // no echo, so nothing rings on
      core.Reset();
      fx::Live live; live.throwing = live.repeating = false; live.beat_s = 0.5f;
      float l[128], r[128]; long n = 0;
      for (int blk = 0; blk < 1200; ++blk) {
        for (int i = 0; i < 128; ++i, ++n) l[i] = r[i] = 0.5f * sinf(6.2831853f * 90.f * n / sr);
        core.Process(l, r, 128, fx::Morph(d, moved && blk < 400 ? -100 : 0), live);
      }
      for (int i = 0; i < 128; ++i) last[i] = l[i];
    };
    float x[128], y[128]; render(false, x); render(true, y);
    float diff = 0.f;
    for (int i = 0; i < 128; ++i) if (fabsf(x[i] - y[i]) > diff) diff = fabsf(x[i] - y[i]);
    printf("     after DARK and back, largest difference %.7f\n", diff);
    Check(diff < 1e-6f, "back to clean is clean");
  }
  // drum-like hits: the roll loops in time, noise follows the drums, turning back is exact
  {
    auto drum = [&](long n) { const float t = (float)(n % (long)(sr / 2)) / sr; return 0.8f * expf(-t * 25.f) * sinf(6.2831853f * 180.f * t + 1.2f); };
    fx::Core core; core.Init(sr);
    core.SetBuffers(nullptr, 0, rep.data(), (int)rep.size() / 2);
    core.Reset();
    fx::Live live; live.throwing = live.repeating = false; live.beat_s = 0.5f;
    float l[128], r[128], peak = 0.f, silent = 0.f; long n = 0;
    auto run = [&](int m, int blocks, bool drums) {
      for (int blk = 0; blk < blocks; ++blk) {
        for (int i = 0; i < 128; ++i, ++n) l[i] = r[i] = drums ? drum(n) : 0.f;
        core.Process(l, r, 128, fx::Morph(d, m), live);
        for (int i = 0; i < 128; ++i) peak = fmaxf(peak, fabsf(l[i]));
      }
    };
    run(0, 600, true);
    run(100, 700, true);
    Check(core.looping() && core.loop_length() == fx::FitSamples(0.125f, sr, (int)rep.size() / 2), "roll is running at 100 %");
    run(76, 100, true);
    Check(!core.looping() && peak <= 1.f, "below 80 % the drums come back");
    run(100, 200, false); run(78, 100, false);
    run(78, 2000, false);
    for (int i = 0; i < 128; ++i) silent = fmaxf(silent, fabsf(l[i]));
    Check(silent < 1e-4f, "no drums, no noise");
  }
  // the riser is steady: with drum hits every half second (roll taken out, so only the riser is
  // measured) the noise level stays flat between hits, and it fades out after the drums stop
  {
    auto drum = [&](long n) { const float t = (float)(n % (long)(sr / 2)) / sr; return 0.8f * expf(-t * 25.f) * sinf(6.2831853f * 180.f * t + 1.2f); };
    fx::Core core; core.Init(sr); core.Reset();
    fx::Live live; live.throwing = live.repeating = false; live.beat_s = 0.5f;
    fx::Params p100 = fx::Morph(d, 100); p100.stutter = 0.f;   // no roll: only the riser
    float l[128], r[128]; long n = 0; float lo = 1e9f, hi = 0.f;
    for (int blk = 0; blk < 3000; ++blk) {
      for (int i = 0; i < 128; ++i, ++n) l[i] = r[i] = drum(n);
      core.Process(l, r, 128, p100, live);
      if (blk > 1500) { lo = fminf(lo, core.noise_amp_); hi = fmaxf(hi, core.noise_amp_); }
    }
    printf("     noise level between hits: %.4f .. %.4f\n", lo, hi);
    Check(lo > 0.9f * hi && hi > 0.5f, "riser level steady while the drums play (no pumping)");
    float after = 1.f; long stop_n = n;
    for (int blk = 0; blk < 1200; ++blk) {
      for (int i = 0; i < 128; ++i, ++n) l[i] = r[i] = 0.f;
      core.Process(l, r, 128, p100, live);
      if (n - stop_n > (long)(3.0f * sr)) after = fminf(after, core.noise_amp_);
    }
    Check(after < 1e-4f, "riser fades out within 3 s of the drums stopping");
  }
  {
    auto render = [&](bool moved, float *last) {
      fx::Core core; core.Init(sr); core.Reset();
      fx::Live live; live.throwing = live.repeating = false; live.beat_s = 0.5f;
      float l[128], r[128]; long n = 0;
      for (int blk = 0; blk < 1200; ++blk) {
        for (int i = 0; i < 128; ++i, ++n) l[i] = r[i] = 0.5f * sinf(6.2831853f * 90.f * n / sr);
        core.Process(l, r, 128, fx::Morph(d, moved && blk < 400 ? 100 : 0), live);
      }
      for (int i = 0; i < 128; ++i) last[i] = l[i];
    };
    float x[128], y[128]; render(false, x); render(true, y);
    float diff = 0.f;
    for (int i = 0; i < 128; ++i) diff = fmaxf(diff, fabsf(x[i] - y[i]));
    Check(diff < 1e-6f, "back from LIFT is clean");
  }
  puts(bad ? "FAILED" : "ALL PASSED");
  return bad;
}
