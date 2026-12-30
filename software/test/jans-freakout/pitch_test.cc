// Host tests for lane types, 3PO patterns, ties/accents and pitch through a scale.
// Build: g++ -std=c++14 -O2 -Wall -Wextra -I.. pitch_test.cc -o pitch_test
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <vector>
#include "JF_Engine.h"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

// A minor pentatonic stand-in for the firmware quantizer: 5 degrees per octave.
static int g_last_lane = -1;
static int32_t MinorPent(int lane, int note) {
  static const int semis[5] = {0, 3, 5, 7, 10};
  g_last_lane = lane;
  int idx = note - 64;
  int oct = idx / 5, rel = idx % 5;
  if (rel < 0) { --oct; rel += 5; }
  return (semis[rel] + 12 * oct) * 128;
}

static const int kTicksPerStep = 2083;          // 120 BPM, x4 -> 125 ms per step (60 us ticks)

static void SetupAcid(jf::Engine &e) {
  e.default_scale = 1; e.acid_scale = 2;
  e.Init();
  e.pitch_fn = MinorPent;
  e.LoadKit(1);
  e.lane[1].octj = e.lane[1].repeat = e.lane[1].bias = 0;   // these tests check the plain melody (extras: pitchx_test)
  e.ResetPosition();
}

static std::set<int32_t> AllowedPitches(int range, int trans, int oct) {
  std::set<int32_t> a;
  for (int d = 0; d <= range; ++d) a.insert(MinorPent(1, 64 + d + trans) + oct * 1536);
  return a;
}

int main() {
  // ---- 1. pitch outputs are always scale notes -----------------------------------------
  {
    jf::Engine e; SetupAcid(e);
    e.lane[1].slew = 0;                                  // jump, so only scale notes appear
    std::set<int32_t> allowed = AllowedPitches(7, 0, 0), seen;
    for (int t = 0; t < kTicksPerStep * 200; ++t) {
      e.Tick();
      if (t > kTicksPerStep) seen.insert(e.out[1]);
    }
    int bad = 0;
    for (int32_t v : seen) if (!allowed.count(v) && v != 0) ++bad;
    CHECK(bad == 0, "%d pitch values were not scale notes", bad);
    CHECK(seen.size() >= 4, "only %zu distinct notes over 200 steps", seen.size());
    CHECK(g_last_lane == 1, "scale hook got lane %d, wanted 1", g_last_lane);
    printf("1. %zu distinct notes, all in the scale\n", seen.size());
  }

  // ---- 2. transpose and octave shift the same notes ---------------------------------
  {
    jf::Engine e; SetupAcid(e);
    e.lane[1].slew = 0; e.lane[1].trans = 3; e.lane[1].oct = 1; e.lane[1].range = 4;
    e.ResetPosition();
    std::set<int32_t> allowed = AllowedPitches(4, 3, 1), seen;
    for (int t = 0; t < kTicksPerStep * 100; ++t) { e.Tick(); if (t > kTicksPerStep) seen.insert(e.out[1]); }
    int bad = 0;
    for (int32_t v : seen) if (!allowed.count(v) && v != 0) ++bad;
    CHECK(bad == 0, "transpose/octave: %d notes outside the expected set", bad);
    printf("2. transpose +3 degrees, +1 octave ok\n");
  }

  // ---- 3. range 0 = root only -----------------------------------------------------------
  {
    jf::Engine e; SetupAcid(e);
    e.lane[1].slew = 0; e.lane[1].range = 0;
    std::set<int32_t> seen;
    for (int t = 0; t < kTicksPerStep * 100; ++t) { e.Tick(); if (t > kTicksPerStep) seen.insert(e.out[1]); }
    CHECK(seen.size() == 1 && *seen.begin() == MinorPent(1, 64), "range 0 should give only the root");
    printf("3. range 0 stays on the root\n");
  }

  // ---- 4. follower shares the leader's steps; pitch holds on rests -------------------
  {
    jf::Engine e; SetupAcid(e);
    e.lane[1].slew = 0;
    int mismatch = 0, rests = 0, moved_on_rest = 0;
    int32_t last_pitch = e.out[1];
    for (int t = 0; t < kTicksPerStep * 300; ++t) {
      e.Tick();
      if (e.st[0].step_pos != e.st[1].step_pos || e.st[0].cycle != e.st[1].cycle ||
          e.st[0].active != e.st[1].active) ++mismatch;
      if (!e.st[1].active && t > kTicksPerStep) { ++rests; if (e.out[1] != last_pitch) ++moved_on_rest; }
      last_pitch = e.out[1];
    }
    CHECK(mismatch == 0, "follower out of step with its leader %d times", mismatch);
    CHECK(rests > 1000, "expected rests in the pattern, saw %d ticks", rests);
    CHECK(moved_on_rest == 0, "pitch moved %d times during rests", moved_on_rest);
    printf("4. follower in lockstep, pitch holds through %d rest ticks\n", rests);
  }

  // ---- 5. slides glide smoothly and arrive -------------------------------------------
  {
    jf::Engine e; SetupAcid(e);
    e.lane[0].tie = 100;                                 // lots of slides
    e.lane[1].slew = 40;                                 // about 60 ms
    int slides = 0, max_step_per_tick = 0, checked = 0, late = 0;
    int32_t prev = e.out[1];
    uint32_t seen_cycle = 0xFFFFFFFFu; int64_t interval = 0; bool sliding = false;
    for (int t = 0; t < kTicksPerStep * 400; ++t) {
      e.Tick();
      const jf::LaneState &s = e.st[1];
      if (s.cycle != seen_cycle) {                       // a new step began on this tick
        seen_cycle = s.cycle;
        sliding = s.slide_in && s.active && (s.pitch_cur >> 8) != s.pitch_target;
        interval = llabs((long long)s.pitch_target - (long long)prev);
      }
      if (sliding) {
        ++slides;
        int d = abs(e.out[1] - prev);
        if (d > max_step_per_tick) max_step_per_tick = d;
        if (s.phase > 0xE6666666u && interval > 256) {   // last 10% of the step
          ++checked;
          if (llabs((long long)s.pitch_target - (long long)e.out[1]) > interval / 5) ++late;
          sliding = false;
        }
      }
      prev = e.out[1];
    }
    CHECK(slides > 500, "expected sliding ticks, saw %d", slides);
    CHECK(max_step_per_tick < 60, "slide moved %d raw units in one tick (should be smooth)", max_step_per_tick);
    CHECK(checked > 20, "too few slides measured (%d)", checked);
    CHECK(late == 0, "%d of %d slides were still >20%% short at the end of the step", late, checked);
    printf("5. %d sliding ticks, max %d raw/tick, %d slides arrived on time\n", slides, max_step_per_tick, checked);
  }

  // ---- 6. GATE lane: accents are double level, ties hold the gate -----------------
  {
    jf::Engine e; SetupAcid(e);                          // gate lane: level 30 -> 3 V, accent 6 V
    std::set<int32_t> levels;
    int held_cycles = 0, held_dropouts = 0, boundaries_held = 0, boundary_drops = 0;
    bool prev_high = false; uint32_t prev_cycle = 0;
    for (int t = 0; t < kTicksPerStep * 400; ++t) {
      e.Tick();
      if (e.out[0] != 0) levels.insert(e.out[0]);
      if (e.st[0].held && e.st[0].phase > 0x10000000u && e.out[0] == 0) ++held_dropouts;
      if (e.st[0].held) ++held_cycles;
      if (e.st[0].cycle != prev_cycle) {                 // a step boundary
        if (e.st[0].slide_in || e.st[0].prev_held) {
          ++boundaries_held;
          if (!prev_high) ++boundary_drops;
        }
        prev_cycle = e.st[0].cycle;
      }
      prev_high = e.out[0] != 0;
    }
    CHECK(levels.count(4608) && levels.count(9216), "expected 3 V and 6 V gates");
    CHECK(levels.size() == 2, "gate has %zu distinct levels, wanted 2", levels.size());
    CHECK(held_cycles > 1000, "expected tied steps (%d)", held_cycles);
    CHECK(held_dropouts == 0, "gate dropped %d times inside a tied step", held_dropouts);
    CHECK(boundaries_held > 20, "expected tied boundaries, saw %d", boundaries_held);
    CHECK(boundary_drops == 0, "gate fell at %d tied boundaries (should stay high)", boundary_drops);
    printf("6. accents 3 V/6 V, %d tied boundaries with no gap\n", boundaries_held);
  }

  // ---- 7. 3PO density is a pure threshold, measured through the public API ----------
  {
    jf::Engine e; SetupAcid(e);
    e.lane[0].tie = 0; e.lane[0].accent = 0; e.lane[0].steps = 32; e.lane[0].prob = 100;
    e.lane[1].follow = 0;                                // keep lane 2 out of the way
    // Run one full 32-step pattern per density and record which steps sounded.
    auto run = [&](int dens, uint16_t seed) {
      e.lane[0].density = (uint8_t)dens; e.lane[0].seed = seed;
      e.ResetPosition();
      uint32_t bits = 0; uint32_t last_cycle = 0xFFFFFFFFu;
      for (int t = 0; t < kTicksPerStep * 33; ++t) {
        e.Tick();
        if (e.st[0].cycle != last_cycle && e.st[0].cycle < 32) {
          last_cycle = e.st[0].cycle;
          if (e.st[0].active) bits |= 1u << e.st[0].step_pos;
        }
      }
      return bits;
    };
    int subset_fail = 0; long ones_lo = 0, ones_hi = 0, n = 0, ones_7 = 0, ones_14 = 0;
    for (int seed = 1; seed <= 60; ++seed) {
      uint32_t b8 = run(1, (uint16_t)seed), b11 = run(4, (uint16_t)seed), b14 = run(7, (uint16_t)seed);   // v7.6: 0..7
      uint32_t b7 = run(0, (uint16_t)seed);
      if ((b8 & ~b11) || (b11 & ~b14)) ++subset_fail;
      ones_7 += __builtin_popcount(b7); ones_lo += __builtin_popcount(b8);
      ones_hi += __builtin_popcount(b11); ones_14 += __builtin_popcount(b14); ++n;
    }
    CHECK(subset_fail == 0, "raising density removed hits for %d seeds", subset_fail);
    CHECK(ones_14 == n * 32, "density 7 should hit every step (%ld of %ld)", ones_14, n * 32);
    double p7 = (double)ones_7 / (n * 32), p8 = (double)ones_lo / (n * 32), p11 = (double)ones_hi / (n * 32);
    CHECK(p7 > 0.04 && p7 < 0.18, "density 0 rate %.2f, wanted about 0.10", p7);
    CHECK(p8 > 0.15 && p8 < 0.33, "density 1 rate %.2f, wanted about 0.24", p8);
    CHECK(p11 > 0.50 && p11 < 0.75, "density 4 rate %.2f, wanted about 0.66", p11);
    printf("7. density rates 0:%.2f 1:%.2f 4:%.2f 7:1.00, hits only ever added\n", p7, p8, p11);
  }

  // ---- 8. loop repeats the melody ------------------------------------------------------
  {
    jf::Engine e; SetupAcid(e);
    e.lane[0].loop = 8; e.lane[1].slew = 0; e.lane[0].tie = 0; e.lane[0].density = 5;
    e.ResetPosition();
    std::vector<int32_t> mid;
    uint32_t last_cycle = 0xFFFFFFFFu;
    for (int t = 0; t < kTicksPerStep * 40; ++t) {
      e.Tick();
      if (e.st[1].phase > 0x80000000u && e.st[1].cycle != last_cycle) { last_cycle = e.st[1].cycle; mid.push_back(e.out[1]); }
    }
    int diff = 0;
    for (size_t i = 8; i + 8 < mid.size(); ++i) if (mid[i] != mid[i + 8]) ++diff;   // pass 2 vs pass 3
    CHECK(mid.size() >= 36, "only %zu steps sampled", mid.size());
    CHECK(diff == 0, "melody did not repeat every 8 steps (%d differences)", diff);
    printf("8. loop 8 repeats the melody exactly\n");
  }

  // ---- 9. TRIG length is fixed in ms, whatever the step length ----------------------
  {
    jf::Engine e; e.Init();                              // kit 0: lane 0 is a TRIG kick, width 10 ms
    int run_len = 0, max_run = 0, min_run = 1 << 30, pulses = 0;
    for (int t = 0; t < kTicksPerStep * 64; ++t) {
      e.Tick();
      if (e.out[0] != 0) ++run_len;
      else if (run_len) { ++pulses; if (run_len > max_run) max_run = run_len; if (run_len < min_run) min_run = run_len; run_len = 0; }
    }
    CHECK(pulses >= 3, "expected kick pulses, saw %d", pulses);
    CHECK(max_run >= 164 && max_run <= 168 && min_run == max_run, "10 ms trigger lasted %d..%d ticks (wanted ~166)", min_run, max_run);
    // slow lane: x1 ratio at 60 BPM is a 1 s step; the trigger must still be 10 ms
    e.lane[0].ratio = (uint8_t)jf::FindRatio(1, 1); e.SetBpm10(600); e.lane[0].preset = jf::kEuclidOff;
    e.lane[0].steps = 0; e.ResetPosition();
    run_len = 0; max_run = 0;
    for (int t = 0; t < 16667 * 3; ++t) { e.Tick(); if (e.out[0] != 0) { ++run_len; if (run_len > max_run) max_run = run_len; } else run_len = 0; }
    CHECK(max_run >= 164 && max_run <= 168, "slow-step trigger lasted %d ticks (wanted ~166)", max_run);
    printf("9. TRIG length is 10 ms at any tempo/ratio (%d ticks)\n", max_run);
  }

  // ---- 10. outputs stay inside the DAC range even with big octave shifts -------------
  {
    jf::Engine e; SetupAcid(e);
    e.lane[1].oct = 3; e.lane[1].range = 24; e.lane[1].trans = 24; e.lane[1].slew = 0;
    e.out_min = -15360; e.out_max = 15360;
    bool ok = true;
    for (int t = 0; t < kTicksPerStep * 100; ++t) { e.Tick(); if (e.out[1] < e.out_min || e.out[1] > e.out_max) ok = false; }
    CHECK(ok, "pitch left the DAC range");
    e.out_min = -4608; e.out_max = 10752;                // a non-20Vpp board
    ok = true;
    for (int t = 0; t < kTicksPerStep * 100; ++t) { e.Tick(); if (e.out[1] < e.out_min || e.out[1] > e.out_max) ok = false; }
    CHECK(ok, "pitch left the narrower DAC range");
    printf("10. pitch clamps to the real DAC range\n");
  }

  // ---- 11. type switching sets sensible defaults -----------------------------------------
  {
    jf::Engine e; e.Init();
    e.SetType(4, jf::TYPE_TRIG);
    CHECK(e.lane[4].width == 10 && e.lane[4].shape == jf::SHAPE_GATE, "TRIG defaults");
    e.SetType(4, jf::TYPE_GATE);
    CHECK(e.lane[4].width == 50 && e.lane[4].level == 30, "GATE defaults");
    e.SetType(4, jf::TYPE_CV);
    CHECK(e.lane[4].shape == jf::SHAPE_SINE && e.lane[4].level == 50, "CV defaults");
    // follow rules: not itself, not a lane that itself follows
    e.lane[4].follow = 5;                                // lane 5 (index 4) following itself
    CHECK(e.LeaderOf(4) == 4, "a lane following itself uses its own pattern");
    e.lane[5].follow = 7; e.lane[6].follow = 6;          // each follows the other
    CHECK(e.LeaderOf(5) == 5 && e.LeaderOf(6) == 6, "follow loops must be cut");
    e.lane[3].follow = 3;                                // lane 4 follows lane 3 (index 2, which follows nobody)
    CHECK(e.LeaderOf(3) == 2, "a plain follow works");
    printf("11. type defaults and follow rules ok\n");
  }

  printf(fails ? "\n%d FAILURES\n" : "\nALL PASS\n", fails);
  return fails ? 1 : 0;
}
