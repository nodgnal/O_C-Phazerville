// Pitch extras: OJ (octave jump), RP (repeat), BI (root/fifth bias)
// g++ -std=c++14 -O2 -Wall -Wextra -I.. pitchx_test.cc -o pitchx_test
#include "JF_Engine.h"
#include <cstdio>
#include <cstdlib>
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

// natural minor as the "quantizer": degree -> semitone
static int32_t Minor(int, int note) {
  static const int st[7] = {0, 2, 3, 5, 7, 8, 10};
  int d = note - 64; int oct = d >= 0 ? d / 7 : -((-d + 6) / 7); int k = d - oct * 7;
  return (oct * 12 + st[k]) * 128;
}
static void Setup(jf::Engine &e, int oj, int rp, int bi, int range = 7) {
  e.Init(); e.LoadKit(1); e.pitch_fn = Minor;
  e.lane[0].density = 7; e.lane[0].tie = 0;            // every step a new note, no slides
  jf::LaneSettings &p = e.lane[1]; p.octj = (uint8_t)oj; p.repeat = (uint8_t)rp; p.bias = (uint8_t)bi; p.range = (uint8_t)range; p.slew = 0;
  e.SetBpm10(2400); e.ResetPosition();
}
// one note per step for n steps
static int Grab(jf::Engine &e, int32_t *o, int n) {
  uint32_t last = e.st[1].cycle; int k = 0;
  for (long t = 0; t < 50000000L && k < n; ++t) { e.Tick(); if (e.st[1].cycle != last) { last = e.st[1].cycle; o[k++] = e.st[1].pitch_target; } }
  return k;
}
static int Semis(int32_t raw) { int s = raw / 128; return ((s % 12) + 12) % 12; }

int main() {
  static jf::Engine e; static int32_t a[512], b[512];
  // 1. all off = plain melody: notes in 0..range of the scale, no octave jumps
  { Setup(e, 0, 0, 0); Grab(e, a, 256); int bad = 0;
    for (int i = 0; i < 256; ++i) { bool ok = false; for (int d = 0; d <= 7; ++d) if (Minor(1, 64 + d) == a[i]) ok = true; if (!ok) ++bad; }
    CHECK(bad == 0, "%d notes outside the range", bad); }
  // 2. RP 100: one note, held for the whole pattern
  { Setup(e, 0, 100, 0); Grab(e, a, 128); int diff = 0; for (int i = 1; i < 128; ++i) diff += a[i] != a[0];
    CHECK(diff == 0, "RP 100 changed note %d times", diff); }
  // 3. RP 50: more repeats than RP 0, fewer than all
  { int rep0 = 0, rep50 = 0;
    Setup(e, 0, 0, 0); Grab(e, a, 400); for (int i = 1; i < 400; ++i) rep0 += a[i] == a[i-1];
    Setup(e, 0, 50, 0); Grab(e, b, 400); for (int i = 1; i < 400; ++i) rep50 += b[i] == b[i-1];
    printf("repeats: RP 0 %d/399, RP 50 %d/399\n", rep0, rep50);
    CHECK(rep50 > rep0 + 80 && rep50 < 360, "RP 50 repeats %d (RP 0 %d)", rep50, rep0); }
  // 4. BI 100: every note is the root or the fifth
  { Setup(e, 0, 0, 100, 14); Grab(e, a, 300); int bad = 0, roots = 0, fifths = 0;
    for (int i = 0; i < 300; ++i) { int s = Semis(a[i]); if (s == 0) ++roots; else if (s == 7) ++fifths; else ++bad; }
    printf("BI 100: %d roots, %d fifths\n", roots, fifths);
    CHECK(bad == 0 && roots > 0 && fifths > 0, "BI 100: %d other notes", bad); }
  // 5. BI 50: more roots/fifths than BI 0
  { int rf0 = 0, rf50 = 0;
    Setup(e, 0, 0, 0, 14); Grab(e, a, 400); for (int i = 0; i < 400; ++i) { int s = Semis(a[i]); rf0 += s == 0 || s == 7; }
    Setup(e, 0, 0, 50, 14); Grab(e, b, 400); for (int i = 0; i < 400; ++i) { int s = Semis(b[i]); rf50 += s == 0 || s == 7; }
    CHECK(rf50 > rf0 + 60, "BI 50 root/fifth %d vs %d", rf50, rf0); }
  // 6. OJ 100: every note is the OJ 0 note moved exactly one octave up or down, both directions used
  { Setup(e, 0, 0, 0); Grab(e, a, 256); Setup(e, 100, 0, 0); Grab(e, b, 256); int up = 0, dn = 0, bad = 0;
    for (int i = 0; i < 256; ++i) { int d = b[i] - a[i]; if (d == 1536) ++up; else if (d == -1536) ++dn; else ++bad; }
    CHECK(bad == 0 && up > 60 && dn > 60, "OJ 100: up %d down %d other %d", up, dn, bad); }
  // 7. OJ 20: about a fifth of the notes jump
  { Setup(e, 0, 0, 0); Grab(e, a, 400); Setup(e, 20, 0, 0); Grab(e, b, 400); int j = 0, bad = 0;
    for (int i = 0; i < 400; ++i) { int d = b[i] - a[i]; if (d == 1536 || d == -1536) ++j; else if (d) ++bad; }
    CHECK(bad == 0 && j > 50 && j < 120, "OJ 20 jumped %d/400 (other %d)", j, bad); }
  // 8. everything on: the melody still repeats exactly every pass (16 steps), and stays in range
  { Setup(e, 40, 40, 40, 24); e.lane[1].oct = 3; Grab(e, a, 160); int diff = 0, out = 0;
    for (int i = 16; i < 160; ++i) diff += a[i] != a[i - 16];
    for (int i = 0; i < 160; ++i) out += a[i] < e.out_min || a[i] > e.out_max;
    CHECK(diff == 0 && out == 0, "pass repeat diff %d, out of range %d", diff, out); }
  // 9. a CV can push the extras (input 1 -> lane 2 RP, offset +100 %)
  { Setup(e, 0, 0, 0); e.mod[0].target = 2; e.mod[0].param = jf::JM_REPEAT; e.mod[0].offset = 20;
    for (int t = 0; t < 2000; ++t) e.Tick();
    Grab(e, a, 64); int diff = 0; for (int i = 33; i < 64; ++i) diff += a[i] != a[32];
    CHECK(e.eff[1].repeat == 100 && e.lane[1].repeat == 0 && diff == 0, "CV RP: eff %d, diff %d", e.eff[1].repeat, diff); }
  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails != 0;
}
