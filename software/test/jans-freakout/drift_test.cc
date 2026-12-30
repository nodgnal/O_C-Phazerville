// DRIFT and LOCK
// g++ -std=c++14 -O2 -Wall -Wextra -I.. drift_test.cc -o drift_test
#include "JF_Engine.h"
#include <cstdio>
#include <cstring>
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

// run until lane 0 has played `passes` full passes; collect the gate pattern seen on each
struct Run { uint32_t gate[64]; int n = 0; };
static void Collect(jf::Engine &e, int passes, Run &r) {
  uint32_t g, a, t; int len, pos; uint32_t last_cycle = 0xFFFFFFFF; r.n = 0;
  for (long k = 0; k < 60000L * passes * 4 && r.n < passes; ++k) {
    e.Tick();
    if (e.st[0].cycle != last_cycle) {
      last_cycle = e.st[0].cycle;
      if (e.PatternOf(0, g, a, t, len, pos) && pos == (e.lane[0].rot % len) && last_cycle % len == 0) r.gate[r.n++] = g;
    }
  }
}
static jf::Engine &Make(jf::Engine &e) {
  e.Init(); e.LoadKit(1);                       // lane 1 = 3PO gate, lane 2 follows it
  e.lane[0].steps = 16; e.lane[0].density = 3; e.lane[0].ratio = (uint8_t)jf::FindRatio(8, 1);
  e.lane[1].ratio = e.lane[0].ratio; e.SetBpm10(2400); e.ResetPosition();
  return e;
}
int main() {
  static jf::Engine e;
  // 1. drift 0 = the pattern never changes
  { Make(e); Run r; Collect(e, 6, r);
    CHECK(r.n == 6, "collected %d passes", r.n);
    for (int i = 1; i < r.n; ++i) CHECK(r.gate[i] == r.gate[0], "drift 0 changed the pattern at pass %d", i); }
  // 2. drift 25 %: it changes, but only some steps per pass (about 25 % of the steps re-rolled)
  { Make(e); e.lane[0].drift = 25; Run r; Collect(e, 30, r);
    int changed_passes = 0, diff = 0;
    for (int i = 1; i < r.n; ++i) { uint32_t d = r.gate[i] ^ r.gate[i-1]; if (d) ++changed_passes; diff += __builtin_popcount(d); }
    CHECK(changed_passes > 10, "drift 25 changed only %d of %d passes", changed_passes, r.n - 1);
    CHECK(diff < 16 * (r.n - 1) / 2, "drift 25 changes too many steps: %d", diff);
    printf("drift 25: %d/%d passes changed, %d step flips total\n", changed_passes, r.n - 1, diff); }
  // 3. drift 100 re-rolls everything every pass
  { Make(e); e.lane[0].drift = 100; Run r; Collect(e, 12, r);
    int same = 0; for (int i = 1; i < r.n; ++i) if (r.gate[i] == r.gate[i-1]) ++same;
    CHECK(same <= 1, "drift 100 left %d passes unchanged", same); }
  // 4. lock stops drift
  { Make(e); e.lane[0].drift = 100; e.lane[0].lock = 1; Run r; Collect(e, 8, r);
    for (int i = 1; i < r.n; ++i) CHECK(r.gate[i] == r.gate[0], "locked pattern drifted at pass %d", i); }
  // 5. lock ignores seed and density edits, and releasing it picks them up
  { Make(e); Run r0; Collect(e, 2, r0); const uint32_t base = r0.gate[0];
    e.lane[0].lock = 1; e.lane[0].seed = 777; e.lane[0].density = 7; e.ResetPosition();
    Run r; Collect(e, 3, r); CHECK(r.n == 3 && r.gate[0] == base && r.gate[2] == base, "lock did not hold the pattern (%08x vs %08x)", r.gate[0], base);
    e.lane[0].lock = 0; Run r2; Collect(e, 2, r2); CHECK(r2.n == 2 && r2.gate[1] != base, "unlock did not pick up the new seed"); }
  // 6. a lock taken after some drift keeps the drifted pattern, also through reset
  { Make(e); e.lane[0].drift = 100; Run r; Collect(e, 5, r);
    uint32_t g, a, t; int len, pos; e.PatternOf(0, g, a, t, len, pos);
    e.lane[0].lock = 1; e.lane[0].drift = 0; e.ResetPosition();
    uint32_t g2; e.PatternOf(0, g2, a, t, len, pos); CHECK(g2 == g, "reset lost a locked pattern");
    Run r3; Collect(e, 3, r3); for (int i = 0; i < r3.n; ++i) CHECK(r3.gate[i] == g, "locked pass %d differs", i); }
  // 7. unlocked reset goes back to the base pattern
  { Make(e); Run b; Collect(e, 2, b); e.lane[0].drift = 100; Run r; Collect(e, 6, r); e.ResetPosition();
    uint32_t g, a, t; int len, pos; e.PatternOf(0, g, a, t, len, pos);
    CHECK(g == b.gate[0], "reset did not restore the base pattern: %08x vs %08x", g, b.gate[0]); }
  // 8. a follower always plays its leader's pattern, and its pitch moves with the drift
  { Make(e); e.lane[0].drift = 60; int mism = 0, samples = 0;
    uint32_t last = 0xFFFFFFFF;
    for (long k = 0; k < 4000000; ++k) { e.Tick();
      if (e.st[0].cycle != last) { last = e.st[0].cycle; uint32_t g1 = 0, g2 = 0, a = 0, t = 0; int l1 = 0, p1 = 0, l2 = 0, p2 = 0;
        e.PatternOf(0, g1, a, t, l1, p1); e.PatternOf(1, g2, a, t, l2, p2); ++samples; if (g1 != g2 || p1 != p2) ++mism; } }
    CHECK(samples > 100 && mism == 0, "follower out of step with leader: %d of %d", mism, samples); }
  // 9. outputs stay in range while drifting hard
  { Make(e); e.lane[0].drift = 100; e.lane[1].range = 24; int bad = 0;
    for (long k = 0; k < 2000000; ++k) { e.Tick(); for (int c = 0; c < 8; ++c) if (e.out[c] < e.out_min || e.out[c] > e.out_max) ++bad; }
    CHECK(bad == 0, "%d out of range samples", bad); }
  // 10. the melody changes when drift re-rolls steps (pitch lane has more than 2 different note sets over time)
  { Make(e); e.lane[0].drift = 100; e.lane[1].slew = 0; int distinct = 0; int32_t seen[64]; 
    for (long k = 0; k < 3000000; ++k) { e.Tick(); if (e.out[1] != 0) { bool f = false; for (int j = 0; j < distinct; ++j) if (seen[j] == e.out[1]) f = true; if (!f && distinct < 64) seen[distinct++] = e.out[1]; } }
    CHECK(distinct >= 5, "only %d distinct pitches", distinct); }
  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails != 0;
}
