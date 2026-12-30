// SEED BANK: switches land on the first step of a pass, followers switch with leaders,
// lock holds the bank, the melody follows the bank.
// g++ -std=c++14 -O2 -Wall -Wextra -I.. bank_test.cc -o bank_test
#include "JF_Engine.h"
#include <cstdio>
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static void Acid(jf::Engine &e) {
  e.Init(); e.LoadKit(1); e.lane[0].density = 3; e.SetBpm10(2400); e.ResetPosition();
}
static uint32_t Gate(const jf::Engine &e, int l) { uint32_t g = 0, a, t; int len, pos; e.PatternOf(l, g, a, t, len, pos); return g; }
int main() {
  static jf::Engine e;
  // 1. banks have different seeds and patterns
  { Acid(e); uint32_t pats[4];
    for (int b = 0; b < 4; ++b) { e.SelectBank(0, b); e.ResetPosition(); for (int t = 0; t < 100; ++t) e.Tick(); pats[b] = Gate(e, 0); }
    int distinct = 0; for (int i = 0; i < 4; ++i) { bool d = true; for (int j = 0; j < i; ++j) if (pats[j] == pats[i]) d = false; distinct += d; }
    CHECK(distinct >= 3, "only %d distinct bank patterns", distinct); }
  // 2. a switch waits for the first step of the pass, and lands exactly there
  { Acid(e); for (int t = 0; t < 20000; ++t) e.Tick();
    e.SelectBank(0, 2); int switched_at = -1; uint32_t last = e.st[0].cycle;
    for (long t = 0; t < 400000 && switched_at < 0; ++t) { e.Tick();
      if (e.st[0].cycle != last) { last = e.st[0].cycle; if (e.PlayingBank(0) == 2) switched_at = e.st[0].step_pos; }
      else CHECK(e.PlayingBank(0) == 0 || e.st[0].step_pos == 0, "switched mid-step"); }
    CHECK(switched_at == 0, "switch landed on step %d", switched_at);
    CHECK(e.PlayingBank(1) == 2, "follower did not switch with its leader"); }
  // 3. leader and follower stay in step through many switches
  { Acid(e); int mism = 0, n = 0; uint32_t last = 0xFFFFFFFF;
    for (long t = 0; t < 3000000; ++t) { e.Tick();
      if (t % 250000 == 0) e.SelectBank(0, (int)(t / 250000) & 3);
      if (e.st[0].cycle != last) { last = e.st[0].cycle; ++n; if (Gate(e, 0) != Gate(e, 1) || e.st[0].step_pos != e.st[1].step_pos || e.PlayingBank(0) != e.PlayingBank(1)) ++mism; } }
    CHECK(n > 300 && mism == 0, "%d of %d steps out of step", mism, n); }
  // 4. lock holds the bank (and the notes) until unlocked
  { Acid(e); for (int t = 0; t < 20000; ++t) e.Tick();
    const uint32_t g0 = Gate(e, 0); e.lane[0].lock = 1; e.SelectBank(0, 3);
    int32_t notes0[64]; int k0 = 0;
    for (long t = 0; t < 600000; ++t) { e.Tick(); if (t % 9000 == 0 && k0 < 64) notes0[k0++] = e.st[1].pitch_target; }
    CHECK(e.PlayingBank(0) == 0 && Gate(e, 0) == g0, "locked lane switched bank");
    // notes of a locked lane do not follow a new seed either
    e.lane[0].seed = 4321; int32_t notes1[64]; int k1 = 0;
    for (long t = 0; t < 600000; ++t) { e.Tick(); if (t % 9000 == 0 && k1 < 64) notes1[k1++] = e.st[1].pitch_target; }
    int same = 0; for (int i = 0; i < 64; ++i) same += notes0[i] == notes1[i];
    // the sample points land on the same steps (600000 ticks is a whole number of passes at 240 BPM x4)
    CHECK(same == 64, "locked melody changed with the seed: %d/64 equal", same);
    e.lane[0].lock = 0; for (long t = 0; t < 400000; ++t) e.Tick();
    CHECK(e.PlayingBank(0) == 3, "bank did not switch after unlock"); }
  // 5. the melody follows the bank: bank B, back to A, gives A's melody again
  { Acid(e); int32_t a[32], b[32], a2[32];
    auto grab = [&](int32_t *o) { uint32_t last = e.st[1].cycle; int k = 0; while (k < 32) { e.Tick(); if (e.st[1].cycle != last) { last = e.st[1].cycle; o[k++] = e.st[1].pitch_target; } } };
    auto to_pass = [&]() { while (!(e.st[0].step_pos == 0)) e.Tick(); uint32_t c = e.st[0].cycle; while (e.st[0].cycle == c) e.Tick(); };
    for (int t = 0; t < 5000; ++t) e.Tick();
    to_pass(); grab(a);
    e.SelectBank(0, 1); to_pass(); to_pass(); grab(b);
    e.SelectBank(0, 0); to_pass(); to_pass(); grab(a2);
    int ab = 0, aa = 0; for (int i = 0; i < 32; ++i) { ab += a[i] == b[i]; aa += a[i] == a2[i]; }
    CHECK(aa == 32, "back on bank A the melody differs (%d/32)", aa);
    CHECK(ab < 28, "bank B melody too close to A (%d/32)", ab); }
  // 6. kits keep the banks
  { Acid(e); e.SelectBank(3, 2); const uint16_t s = e.lane[3].seed; e.LoadKit(0);
    CHECK(e.lane[3].bank == 2 && e.lane[3].seed == s, "kit load lost the bank"); }
  // 7. copy
  { Acid(e); e.lane[0].seed = 555; e.CopySeedTo(0, 2); e.SelectBank(0, 2);
    CHECK(e.lane[0].seed == 555, "copy to C gave %d", e.lane[0].seed); }
  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails != 0;
}
