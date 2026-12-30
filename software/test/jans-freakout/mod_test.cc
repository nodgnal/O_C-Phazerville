// Host tests for CV modulation: attenuverter, offset, targets, summing, noise.
// Build: g++ -std=c++14 -O2 -Wall -Wextra -I.. mod_test.cc -o mod_test
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include "JF_Engine.h"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const int kV = 1536;                           // raw units per volt
static bool SameLane(const jf::LaneSettings &a, const jf::LaneSettings &b) {   // field by field: struct padding is not defined
  return a.shape == b.shape && a.ratio == b.ratio && a.width == b.width && a.level == b.level && a.offset == b.offset &&
         a.phase == b.phase && a.prob == b.prob && a.steps == b.steps && a.pulses == b.pulses && a.rot == b.rot &&
         a.preset == b.preset && a.loop == b.loop && a.seed == b.seed && a.mute == b.mute && a.type == b.type &&
         a.src == b.src && a.density == b.density && a.accent == b.accent && a.tie == b.tie && a.range == b.range &&
         a.trans == b.trans && a.oct == b.oct && a.slew == b.slew && a.follow == b.follow && a.scale == b.scale && a.root == b.root;
}
static void Settle(jf::Engine &e, int ticks = 4000) { for (int t = 0; t < ticks; ++t) e.Tick(); }

static void Slot(jf::Engine &e, int input, int target, int param, int atten_pct, int offset_pct) {
  e.mod[input].target = (uint8_t)target;
  e.mod[input].param = (uint8_t)param;
  e.mod[input].atten = (int8_t)(atten_pct / 5);
  e.mod[input].offset = (int8_t)(offset_pct / 5);
}

int main() {
  // ---- 1. with no slots, eff is a plain copy and nothing is flagged -------------------
  {
    jf::Engine e; e.Init(); e.LoadKit(1); e.ResetPosition();
    Settle(e, 100);
    bool same = true;
    for (int i = 0; i < 8; ++i) same &= SameLane(e.eff[i], e.lane[i]) && e.modded[i] == 0;
    CHECK(same, "eff should equal lane when no CV slot is set");
    printf("1. no slots: eff == lane\n");
  }

  // ---- 2. +5 V, -5 V and 0 V at 100 %, density base 3 (range 0..7) -------------------
  {
    jf::Engine e; e.Init(); e.LoadKit(1); e.lane[0].density = 3; e.ResetPosition();
    Slot(e, 0, 1, jf::JM_DENSITY, 100, 0);
    e.cv_in[0] = 0;       Settle(e); CHECK(e.eff[0].density == 3, "0 V: density %d, wanted the knob value 3", e.eff[0].density);
    e.cv_in[0] = 5 * kV;  Settle(e); CHECK(e.eff[0].density == 7, "+5 V: density %d, wanted 7 (clamped)", e.eff[0].density);
    e.cv_in[0] = -5 * kV; Settle(e); CHECK(e.eff[0].density == 0, "-5 V: density %d, wanted 0 (clamped)", e.eff[0].density);
    e.cv_in[0] = (int)(2.5 * kV); e.lane[0].density = 0; Settle(e);
    CHECK(e.eff[0].density >= 3 && e.eff[0].density <= 4, "+2.5 V from 0: density %d, wanted 3 or 4 (half of 0..7)", e.eff[0].density);
    CHECK(e.lane[0].density == 0, "the knob value must never change (%d)", e.lane[0].density);
    printf("2. 0 V = knob, +5 V sweeps up, -5 V sweeps down, knob untouched\n");
  }

  // ---- 3. attenuation: 50 %, 25 %, 200 %, and inversion -------------------------------
  {
    jf::Engine e; e.Init(); e.LoadKit(1); e.lane[0].density = 0; e.ResetPosition();
    Slot(e, 0, 1, jf::JM_DENSITY, 50, 0);
    e.cv_in[0] = 5 * kV; Settle(e); CHECK(e.eff[0].density >= 3 && e.eff[0].density <= 4, "50%% atten at +5 V: %d, wanted 3 or 4", e.eff[0].density);
    Slot(e, 0, 1, jf::JM_DENSITY, 25, 0);
    Settle(e); CHECK(e.eff[0].density >= 1 && e.eff[0].density <= 2, "25%% atten at +5 V: %d, wanted 1 or 2", e.eff[0].density);
    Slot(e, 0, 1, jf::JM_DENSITY, 200, 0);
    e.cv_in[0] = (int)(2.5 * kV); Settle(e); CHECK(e.eff[0].density == 7, "200%% atten at +2.5 V: %d, wanted 7", e.eff[0].density);
    e.lane[0].density = 7;
    Slot(e, 0, 1, jf::JM_DENSITY, -100, 0);              // inverted
    e.cv_in[0] = 5 * kV; Settle(e); CHECK(e.eff[0].density == 0, "inverted +5 V from 7: %d, wanted 0", e.eff[0].density);
    e.cv_in[0] = 0; Settle(e); CHECK(e.eff[0].density == 7, "inverted 0 V: %d, wanted 7", e.eff[0].density);
    printf("3. attenuation 25/50/200 %% and inversion\n");
  }

  // ---- 4. offset works with no cable, and adds to the cable ---------------------------
  {
    jf::Engine e; e.Init(); e.LoadKit(1); e.lane[0].density = 0; e.ResetPosition();
    Slot(e, 0, 1, jf::JM_DENSITY, 100, 50);              // no cable, offset +50 %
    e.cv_in[0] = 0; Settle(e); CHECK(e.eff[0].density >= 3 && e.eff[0].density <= 4, "offset +50%% with nothing patched: %d, wanted 3 or 4", e.eff[0].density);
    Slot(e, 0, 1, jf::JM_DENSITY, 100, -100);
    Settle(e); CHECK(e.eff[0].density == 0, "offset -100%%: %d, wanted 0 (clamped)", e.eff[0].density);
    // +2.5 V at 100 % (u = 0.5) with offset -50 % cancels out
    e.lane[0].density = 5; Slot(e, 0, 1, jf::JM_DENSITY, 100, -50);
    e.cv_in[0] = (int)(2.5 * kV); Settle(e); CHECK(e.eff[0].density == 5, "cable +offset cancelling: %d, wanted 5", e.eff[0].density);
    // the sum is clamped to +-1: huge CV and a big offset can never go past the range
    Slot(e, 0, 1, jf::JM_DENSITY, 200, 100);
    e.cv_in[0] = 12 * kV; Settle(e); CHECK(e.eff[0].density == 7, "overload: %d", e.eff[0].density);
    e.cv_in[0] = -12 * kV; e.lane[0].density = 4; Settle(e); CHECK(e.eff[0].density >= 0 && e.eff[0].density <= 7, "overload low: %d", e.eff[0].density);
    printf("4. offset alone, offset + cable, and overload all behave\n");
  }

  // ---- 5. targets: one lane, all lanes, off -------------------------------------------
  {
    jf::Engine e; e.Init(); e.ResetPosition();
    Slot(e, 2, 3, jf::JM_LEVEL, 100, 0);                 // CV 3 -> lane 3 level
    e.cv_in[2] = 5 * kV; Settle(e);
    CHECK(e.eff[2].level == 100, "lane 3 level %d, wanted 100", e.eff[2].level);
    bool others = true; for (int i = 0; i < 8; ++i) if (i != 2 && e.eff[i].level != e.lane[i].level) others = false;
    CHECK(others, "only the target lane may change");
    CHECK((e.modded[2] >> jf::JM_LEVEL) & 1, "modded flag for lane 3 LV");
    Slot(e, 2, jf::kModTargetAll, jf::JM_PROB, 100, 0);  // all lanes' probability, CV -5 V
    e.cv_in[2] = -5 * kV; Settle(e);
    bool all0 = true; for (int i = 0; i < 8; ++i) all0 &= e.eff[i].prob == 0;
    CHECK(all0, "ALL target should move every lane");
    Slot(e, 2, 0, jf::JM_PROB, 100, 0);                  // off again
    Settle(e, 100);
    bool back = true; for (int i = 0; i < 8; ++i) back &= e.eff[i].prob == e.lane[i].prob && e.modded[i] == 0;
    CHECK(back, "turning a slot off returns every lane to its knob value");
    printf("5. one lane, ALL, and OFF\n");
  }

  // ---- 6. two inputs on one setting add up --------------------------------------------
  {
    jf::Engine e; e.Init(); e.LoadKit(1); e.lane[0].density = 0; e.ResetPosition();
    Slot(e, 0, 1, jf::JM_DENSITY, 100, 0); Slot(e, 1, 1, jf::JM_DENSITY, 100, 0);
    e.cv_in[0] = (int)(2.5 * kV); e.cv_in[1] = (int)(2.5 * kV); Settle(e);     // each u = 0.5 -> 3.5 + 3.5 (range 0..7)
    CHECK(e.eff[0].density == 7, "two inputs: %d, wanted 7", e.eff[0].density);
    printf("6. two inputs on one setting sum\n");
  }

  // ---- 7. a noisy input sitting on a rounding boundary does not flicker ------------
  {
    jf::Engine e; e.Init(); e.LoadKit(1); e.lane[0].density = 5; e.ResetPosition();
    Slot(e, 0, 1, jf::JM_DENSITY, 100, 0);
    // u * 7 = 0.5  ->  u = 1/14  ->  cv = 5 V / 14
    const float centre = 5.0f * kV / 14.0f;
    srand(3);
    Settle(e, 2000);
    int changes = 0, prev = -1;
    for (int t = 0; t < 40000; ++t) {
      e.cv_in[0] = (int)(centre + ((rand() % 2001) - 1000) * 0.08f);    // +-80 raw = +-0.05 V of noise
      e.Tick();
      if (t > 4000) { if (prev >= 0 && e.eff[0].density != prev) ++changes; prev = e.eff[0].density; }
    }
    CHECK(changes == 0, "density flickered %d times on a noisy boundary", changes);
    // ... but a real move still gets through
    e.cv_in[0] = 5 * kV; Settle(e);
    CHECK(e.eff[0].density == 7, "a real change must still pass (%d)", e.eff[0].density);
    printf("7. noise on a boundary: 0 flickers, real moves still pass\n");
  }

  // ---- 8. the engine really plays the modulated value ------------------------------
  {
    // probability: gate lane at 100 %, CV -5 V -> 0 %  => silence
    jf::Engine e; e.Init(); e.LoadKit(1); e.ResetPosition();
    Slot(e, 0, 1, jf::JM_PROB, 100, 0); e.cv_in[0] = -5 * kV;
    int high = 0; for (int t = 0; t < 2083 * 40; ++t) { e.Tick(); if (t > 4000 && e.out[0] != 0) ++high; }
    CHECK(high == 0, "probability 0 by CV should silence the gate (%d ticks high)", high);
    e.cv_in[0] = 0;
    high = 0; for (int t = 0; t < 2083 * 40; ++t) { e.Tick(); if (e.out[0] != 0) ++high; }
    CHECK(high > 5000, "and it must come back with 0 V (%d)", high);

    // level: a 3 V gate pushed to full by CV at 50 %: 30 + 0.5*200 = 130 -> clamped to 100 = 10 V
    jf::Engine f; f.Init(); f.LoadKit(1); f.lane[0].density = 7; f.ResetPosition();
    Slot(f, 0, 1, jf::JM_LEVEL, 50, 0); f.cv_in[0] = 5 * kV;
    int32_t top = 0; for (int t = 0; t < 2083 * 20; ++t) { f.Tick(); if (f.out[0] > top) top = f.out[0]; }
    CHECK(top == 15360, "level by CV: peak %d, wanted 15360 (10 V)", top);

    // density: a sparse 3PO lane gets busier with CV
    jf::Engine g; g.Init(); g.LoadKit(1); g.lane[0].density = 0; g.lane[0].tie = 0; g.lane[0].prob = 100; g.ResetPosition();
    auto hits = [&](int cv) { g.cv_in[0] = cv; int n = 0, last = 0; Settle(g, 3000);
      for (int t = 0; t < 2083 * 64; ++t) { g.Tick(); int on = g.out[0] != 0; if (on && !last) ++n; last = on; } return n; };
    Slot(g, 0, 1, jf::JM_DENSITY, 100, 0);
    int sparse = hits(0), busy = hits(5 * kV);
    CHECK(busy > sparse * 3, "density by CV: %d hits at 0 V, %d at +5 V", sparse, busy);

    // seed: a pattern change by CV is a different pattern, and the same CV gives the same pattern again
    jf::Engine h; h.Init(); h.LoadKit(1); h.lane[0].tie = 0; h.ResetPosition();
    Slot(h, 0, 1, jf::JM_SEED, 100, 0);
    auto pat = [&](int cv) { h.cv_in[0] = cv; Settle(h, 3000); h.ResetPosition(); uint32_t b = 0; int last = -1;
      for (int t = 0; t < 2083 * 16; ++t) { h.Tick(); if (h.st[0].cycle != (uint32_t)last && h.st[0].cycle < 16) { last = (int)h.st[0].cycle; if (h.st[0].active) b |= 1u << h.st[0].cycle; } } return b; };
    uint32_t p0 = pat(0), p1 = pat(2 * kV), p0b = pat(0);
    CHECK(p0 != p1, "a different CV should select a different seed pattern");
    CHECK(p0 == p0b, "the same CV should give the same pattern back");
    printf("8. probability, level, density and seed by CV change what the lane plays\n");
  }

  // ---- 9. pulses never exceed the step count; the knob values are never touched ------
  {
    jf::Engine e; e.Init(); e.ResetPosition();
    e.lane[0].steps = 8; e.lane[0].pulses = 2; e.lane[0].preset = jf::kEuclidCustom;
    Slot(e, 0, 1, jf::JM_PULSES, 100, 0); e.cv_in[0] = 5 * kV; Settle(e);
    CHECK(e.eff[0].pulses == 8, "pulses %d, wanted 8 (the step count)", e.eff[0].pulses);
    jf::LaneSettings before[8]; for (int i = 0; i < 8; ++i) before[i] = e.lane[i];
    Slot(e, 1, jf::kModTargetAll, jf::JM_LEVEL, 200, 30); e.cv_in[1] = 3 * kV;
    Settle(e, 20000);
    bool same = true; for (int i = 0; i < 8; ++i) same &= SameLane(before[i], e.lane[i]);
    CHECK(same, "lane[] (the saved knobs) changed by modulation");
    printf("9. pulses capped at steps, saved knobs untouched\n");
  }

  // ---- 10. the CV path is cheap -----------------------------------------------------
  {
    jf::Engine e; e.Init(); e.LoadKit(1); e.ResetPosition();
    for (int s = 0; s < 8; ++s) Slot(e, s, jf::kModTargetAll, s % jf::JM_COUNT, 100, 10);
    for (int s = 0; s < 8; ++s) e.cv_in[s] = (s - 4) * kV;
    Settle(e, 1000);
    for (int i = 0; i < 8; ++i) for (int p = 0; p < jf::JM_COUNT; ++p) (void)p;
    bool ok = true;
    for (int t = 0; t < 200000; ++t) { e.Tick(); for (int i = 0; i < 8; ++i) if (e.out[i] < e.out_min || e.out[i] > e.out_max) ok = false; }
    CHECK(ok, "outputs left the DAC range under heavy modulation");
    printf("10. 8 slots on ALL lanes: outputs stay in range\n");
  }

  printf(fails ? "\n%d FAILURES\n" : "\nALL PASS\n", fails);
  return fails ? 1 : 0;
}
