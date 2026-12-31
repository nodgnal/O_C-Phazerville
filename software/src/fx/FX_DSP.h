// Freakout FX - audio maths. Plain C++ (no Teensy code) so it can be tested on a computer.
// Signal path: input -> break repeat / STUTTER / Chop -> DJ filter -> dirt -> DARK weight -> crush
// -> (+ dub echo) -> (+ plate reverb, fed by the drums and the echo) -> level.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#ifdef ARDUINO
#include <avr/pgmspace.h>
#define FX_FLASH PROGMEM   // Teensy 4: keeps the tables in flash, not RAM1
#else
#define FX_FLASH
#endif
#ifndef FLASHMEM
#define FLASHMEM            // on the PC; on the Teensy it places code in flash, not RAM1
#endif
#define FX_SLOW FLASHMEM __attribute__((noinline))   // in flash and never folded into a RAM1 caller

namespace fx {

constexpr int kEchoDivs = 4;
constexpr int kRepeatDivs = 3;
constexpr float kEchoBeats[kEchoDivs] = { 0.25f, 0.5f, 0.75f, 1.0f };
constexpr float kRepeatBeats[kRepeatDivs] = { 0.25f, 0.5f, 1.0f };
// Reverb pre-delay (OFF, 1/64, 1/32, 1/16) and gate (OFF, 1/16, 1/8, 1/4, 1/2, 1 bar), in beats.
constexpr int kPreDivs = 4, kGateDivs = 6;
constexpr float kPreBeats[kPreDivs] = { 0.f, 0.0625f, 0.125f, 0.25f };
constexpr float kGateBeats[kGateDivs] = { 0.f, 0.25f, 0.5f, 1.f, 2.f, 4.f };

struct Params {
  int filter = 0;       // -100..-1 low-pass, 0 off, 1..100 high-pass
  int reso = 0;         // 0..100
  int level = 100;      // 0..100 %, 100 = unity
  bool mono = true;     // true: left input feeds both sides
  int echo_div = 2;     // 1/16, 1/8, dotted 1/8, 1/4
  int feedback = 45;    // 0..95 %
  int send = 0;         // 0..100 % always sent to the echo (a throw sends 100%)
  int echo_level = 70;  // 0..100 %
  int repeat_div = 1;   // 1/16, 1/8, 1/4
  bool reverse = false;
  bool bypass = false;
  int drive = 0;        // dirt, 0..100. Only Morph() sets it
  int dark = 0;         // 0..1000: fizz off, low end up, darker echoes. Only Morph() sets it
  bool clean_kick = false;  // the FX page's Clean kick: CRUSH leaves the lows (under about 150 Hz) alone
  // Glitch() sets the rest (Morph() also uses stutter, for the LIFT roll)
  int crush = 0;        // 0..1000, 0 = off
  int crush_rate = 16;  // at full: hold each sample this many samples
  int crush_bits = 5;   // at full: this many bits
  int crush_reso = 75;  // squelch resonance at full
  float stutter = 0.f;  // loop length in beats, 0 = off
  bool stutter_rev = false;
  // Chop() sets these: PING-PONG step 1..5 or JUMP step 1..6, 0 = off
  int chop_pong = 0;
  int chop_jump = 0;
  uint32_t chop_seed = 1;
  // plate reverb: the FX page rows; Space() moves mix, decay and gate
  int rv_size = 60;     // 0..100: the plate's size, 50 % to 100 % of its delay lengths
  int rv_decay = 50;    // 0..100: tail length
  int rv_mix = 0;       // 0..100 %: how much reverb is added (0 = off)
  int rv_tone = 50;     // 0..100: dark to bright
  int rv_pre = 0;       // pre-delay: OFF, 1/64, 1/32, 1/16
  int rv_gate = 0;      // gate: OFF, 1/16, 1/8, 1/4, 1/2, 1 bar (opens on each drum hit)
};

// What changes from moment to moment: gates and tempo.
struct Live {
  bool throwing = false;
  bool repeating = false;
  float beat_s = 0.5f;
};

inline int ClampI(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

inline void Clamp(Params &p) {
  p.filter = ClampI(p.filter, -100, 100);
  p.reso = ClampI(p.reso, 0, 100);
  p.level = ClampI(p.level, 0, 100);
  p.echo_div = ClampI(p.echo_div, 0, kEchoDivs - 1);
  p.feedback = ClampI(p.feedback, 0, 95);
  p.send = ClampI(p.send, 0, 100);
  p.echo_level = ClampI(p.echo_level, 0, 100);
  p.repeat_div = ClampI(p.repeat_div, 0, kRepeatDivs - 1);
  p.drive = ClampI(p.drive, 0, 100);
  p.dark = ClampI(p.dark, 0, 1000);
  p.crush = ClampI(p.crush, 0, 1000);
  p.crush_rate = ClampI(p.crush_rate, 1, 32);
  p.crush_bits = ClampI(p.crush_bits, 3, 16);
  p.crush_reso = ClampI(p.crush_reso, 0, 90);
  if (!(p.stutter > 0.f)) p.stutter = 0.f;
  p.chop_pong = ClampI(p.chop_pong, 0, 5);
  p.chop_jump = ClampI(p.chop_jump, 0, 6);
  p.rv_size = ClampI(p.rv_size, 0, 100);
  p.rv_decay = ClampI(p.rv_decay, 0, 100);
  p.rv_mix = ClampI(p.rv_mix, 0, 100);
  p.rv_tone = ClampI(p.rv_tone, 0, 100);
  p.rv_pre = ClampI(p.rv_pre, 0, kPreDivs - 1);
  p.rv_gate = ClampI(p.rv_gate, 0, kGateDivs - 1);
}

// Morph: one position, -100..+100, that takes the settings from where you left them towards a
// bigger sound. Below 0 is DARK (closes a low-pass, adds dirt and weight). Above 0 is LIFT:
// opens a high-pass up to 70 %, then holds it and adds drive, with a drum roll from 80 %. Both add
// resonance, echo send and feedback, and never turn one of those down: a setting already past the
// end value stays where it is. 0 returns the settings unchanged. From 70 % on, each fader click
// takes some values from the tuned tables below.
struct Flavour {
  int reso = 80, send = 80, feedback = 86;  // where each ends up at 100 %
  int echo_div = -1;                        // -1 keeps the FX page's echo time
};
static constexpr int kDarkFilter = 92, kLiftFilter = 68;   // where the filter ends up

// Knob travel to effect, both in 0..100 (result in tenths of a percent): the first 40 % of the
// fader covers 60 % of the change quickly, and the other 60 % of the fader spreads out the rest.
inline int MorphCurve(int m) { return m <= 40 ? m * 15 : 600 + ((m - 40) * 20 + 1) / 3; }

// One click of the fader: 5 % up to 40 %, then 2 % for the fine part, either side of CLEAN.
inline int MorphStep(int pos, int dir) {
  const bool outward = pos == 0 || (pos > 0) == (dir > 0);
  const int m = pos < 0 ? -pos : pos;
  const int step = (outward ? m >= 40 : m > 40) ? 2 : 5;
  return ClampI(pos + (dir > 0 ? step : -step), -100, 100);
}

// The top 30 %, tuned by ear on the module (the user's Morph tuning sheets, v8.2 and v8.3): one
// entry per fader click from 70 to 100 % (2 % a click; an odd position uses the click below).
// kDarkCut is the DARK low-pass at a clean FX page filter (-80 = 188 Hz); from another filter it
// closes the same share of the way to -92. The level tables are % of the FX page Level, the reso
// tables are added to the curve's resonance, and the roll is 0 off, 1 = 1/8, 2 = 1/16, 3 = 1/32
// notes. At the FX page defaults these give exactly the values on the sheets.
constexpr int kTopFrom = 70, kTopClicks = 16;
static const int8_t kDarkCut[kTopClicks] FX_FLASH   = { -74, -75, -76, -77, -78, -80, -80, -81, -81, -81, -82, -83, -83, -84, -84, -85 };
static const int8_t kDarkLevel[kTopClicks] FX_FLASH = { 49, 48, 46, 45, 44, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43, 43 };
static const int8_t kDarkReso[kTopClicks] FX_FLASH  = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0 };
static const int8_t kLiftLevel[kTopClicks] FX_FLASH = { 100, 100, 99, 98, 97, 96, 95, 94, 93, 92, 91, 90, 90, 90, 90, 90 };
static const int8_t kLiftReso[kTopClicks] FX_FLASH  = { 0, 0, 0, 0, 0, 3, 4, 5, 3, 4, 5, 6, 5, 6, 7, 8 };
static const int8_t kLiftRoll[kTopClicks] FX_FLASH  = { 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 3, 3, 2 };

// How much DARK takes off the level below 70 %, in thousandths of a percent, so that the added
// weight and resonance don't make it louder than clean. a = 0..1000.
inline int DarkTrim(int a) {
  if (a <= 600) return a * 55;
  return a <= 900 ? 33000 + (a - 600) * 93 : 60900 + (a - 900) * 65;
}

inline Params Morph(const Params &base, int pos, const Flavour &fl = Flavour()) {
  Params p = base;
  const bool lift = pos > 0;
  const int m = ClampI(lift ? pos : -pos, 0, 100);
  if (m == 0) return p;
  const int a = MorphCurve(m);
  auto toward = [a](int from, int to) { return from + ((to - from) * a + (to >= from ? 500 : -500)) / 1000; };
  auto more = [&toward](int from, int to) { return toward(from, from > to ? from : to); };
  if (lift) {   // the filter arrives at 70 % (a = 800) and stays there
    const int to = base.filter > kLiftFilter ? base.filter : kLiftFilter;
    const int f = a >= 800 ? 1000 : a * 5 / 4;
    p.filter = base.filter + ((to - base.filter) * f + 500) / 1000;
  } else {
    p.filter = toward(base.filter, base.filter < -kDarkFilter ? base.filter : -kDarkFilter);
  }
  p.reso = more(base.reso, fl.reso);
  if (!lift && a > 600) {   // DARK: ease the resonance through the loud patch, back in full at 100 %
    const int top = base.reso > fl.reso ? base.reso : fl.reso;
    auto at = [&](int c) { return base.reso + ((top - base.reso) * c + 500) / 1000; };
    const int lo = at(600), mid = ClampI(at(900) - 8, lo, top);
    p.reso = a <= 900 ? lo + (mid - lo) * (a - 600) / 300 : mid + (top - mid) * (a - 900) / 100;
  }
  p.send = more(base.send, fl.send);
  p.feedback = more(base.feedback, fl.feedback);
  if (!lift) {
    p.drive = toward(base.drive, 100);
    p.dark = a;
    p.level = base.level - base.level * DarkTrim(a) / 100000;
  } else {
    const int push = a > 800 ? (a - 800) * 5 : 0;          // 0..1000 over the top 30 %
    if (base.drive < 45) p.drive = base.drive + (45 - base.drive) * push / 1000;
    p.level = base.level - base.level * push / 7000;
  }
  if (m >= kTopFrom) {                                     // the tuned top: one entry per click
    const int i = (m - kTopFrom) / 2;
    if (!lift) {
      const int to = base.filter < -kDarkFilter ? base.filter : -kDarkFilter;   // (to - base) * cut / -92, rounded
      p.filter = base.filter + ((to - base.filter) * -kDarkCut[i] - kDarkFilter / 2) / kDarkFilter;
      p.reso = ClampI(p.reso + kDarkReso[i], 0, 100);
      p.level = base.level * kDarkLevel[i] / 100;
    } else {
      p.reso = ClampI(p.reso + kLiftReso[i], 0, 100);
      p.level = base.level * kLiftLevel[i] / 100;
      if (kLiftRoll[i]) {                                  // the roll, in beats
        p.stutter = kLiftRoll[i] == 1 ? 0.5f : (kLiftRoll[i] == 2 ? 0.25f : 0.125f);
        p.stutter_rev = false;
      }
    }
  }
  if (fl.echo_div >= 0) p.echo_div = fl.echo_div;
  return p;
}

// Glitch: the second set of Morph positions, stacked on top of the first. Below 0 is CRUSH
// (fewer samples and bits, then a resonant squelch that opens on each hit; darker from 65 %,
// with echo from 80 %), above 0 is STUTTER: loops the last drum hit at 1/4, 1/8, 1/16, 1/32
// notes up to halfway, then reverse: 1/8, 1/4, 1/2 and one bar. R1/8 and R1/4 hold the hit;
// R1/2 and R1 bar reverse the newest audio at once (the bar up to the moment the loop began).
struct Grit {
  int rate = 16, bits = 5, reso = 75;
  bool triplet = false;
};

// STUTTER has eight fixed positions, one click each.
constexpr int kStutterSteps = 8;
constexpr int kStutterAt[kStutterSteps + 1] = { 0, 12, 25, 38, 50, 62, 75, 88, 100 };

// Which step a position plays: 0 none, 1-4 = 1/4 to 1/32, 5-8 = R1/8 to R1 bar.
inline int StutterZone(int m) {
  if (m <= 0) return 0;
  int z = 1;
  while (z < kStutterSteps && m > kStutterAt[z]) ++z;
  return z;
}

// Loop length of a STUTTER step in beats (a quarter note = 1 beat, a bar = 4).
inline float StutterBeats(int z) {
  static const float kBeats[kStutterSteps + 1] = { 0.f, 1.f, 0.5f, 0.25f, 0.125f, 0.5f, 1.f, 2.f, 4.f };
  return kBeats[ClampI(z, 0, kStutterSteps)];
}

// One click on the Glitch set: STUTTER jumps from step to step, CRUSH moves like Morph FX.
inline int GlitchStep(int pos, int dir) {
  if (pos < 0 || (pos == 0 && dir < 0)) return MorphStep(pos, dir);
  return kStutterAt[ClampI(StutterZone(pos) + (dir > 0 ? 1 : -1), 0, kStutterSteps)];
}

inline Params Glitch(Params p, int pos, const Grit &g = Grit()) {
  const int m = ClampI(pos < 0 ? -pos : pos, 0, 100);
  if (m == 0) return p;
  if (pos < 0) {
    p.crush = MorphCurve(m);
    p.crush_rate = g.rate; p.crush_bits = g.bits; p.crush_reso = g.reso;
    const int from = MorphCurve(80);                  // echo comes in over the last 20 %
    if (p.crush > from) {
      const int push = (p.crush - from) * 1000 / (1000 - from);
      if (p.send < 40) p.send += (40 - p.send) * push / 1000;
      if (p.feedback < 65) p.feedback += (65 - p.feedback) * push / 1000;
    }
  } else {
    p.stutter = StutterBeats(StutterZone(m)) * (g.triplet ? 2.f / 3.f : 1.f);
    p.stutter_rev = StutterZone(m) > kStutterSteps / 2;
  }
  return p;
}

// Chop: the third set, stacked on the other two. On its own, Chop holds the loudest drum hit of
// the last beat (or waits for the next one), so it never loops silence, and lengths over a beat
// grow from the hit as the audio comes in.
// Below 0 is PING-PONG, five clicks. On its own: a 1 bar, 1/2, 1/4, 1/8 or 1/16 loop that turns round
// every repeat. Over STUTTER (Glitch FX): STUTTER's loop, turned round every 1, 2, 4, 8 or 16 repeats.
// Above 0 is JUMP, six clicks: at every seam the loop picks a new length from the click's band
// (1/32-1/16, 1/16-1/8, 1/8-1/4, 1/4-1/2, 1/2-1 bar, any) and a random direction. A loop always
// starts on its own grid; where no length of the band does, the longest shorter one that does plays.
constexpr int kPongSteps = 5, kJumpSteps = 6;
constexpr int kPongAt[kPongSteps + 1] = { 0, 20, 40, 60, 80, 100 };
constexpr int kJumpAt[kJumpSteps + 1] = { 0, 17, 33, 50, 67, 83, 100 };
inline int ChopZone(int pos) {           // 0 clean, PING-PONG 1..5 (pos < 0), JUMP 1..6 (pos > 0)
  const int m = pos < 0 ? -pos : pos;
  const int *at = pos < 0 ? kPongAt : kJumpAt;
  const int steps = pos < 0 ? kPongSteps : kJumpSteps;
  if (m == 0) return 0;
  int z = 1;
  while (z < steps && m > at[z]) ++z;
  return z;
}
inline int ChopStep(int pos, int dir) {
  const int z = (pos < 0 ? -ChopZone(pos) : ChopZone(pos)) + (dir > 0 ? 1 : -1);
  return z < 0 ? -kPongAt[z < -kPongSteps ? kPongSteps : -z] : kJumpAt[z > kJumpSteps ? kJumpSteps : z];
}
// Lengths in 1/32 notes (a bar is 32).
inline int PongUnits(int z) { return 64 >> ClampI(z, 1, kPongSteps); }          // 32 (1 bar) .. 2 (1/16)
inline int PongTurn(int z) { return 1 << (ClampI(z, 1, kPongSteps) - 1); }      // over STUTTER: every 1 .. 16
inline int JumpLo(int z) { return z >= kJumpSteps ? 1 : 1 << (ClampI(z, 1, kJumpSteps) - 1); }   // 1 .. 16
inline int JumpHi(int z) { return z >= kJumpSteps ? 32 : 2 << (ClampI(z, 1, kJumpSteps) - 1); }  // 2 .. 32

struct ChopStyle { uint32_t seed = 1; };
inline Params Chop(Params p, int pos, const ChopStyle &c = ChopStyle()) {
  const int z = ChopZone(pos);
  if (z == 0) return p;
  if (pos < 0) p.chop_pong = z; else p.chop_jump = z;
  p.chop_seed = c.seed;
  return p;
}

// For CV on the sets: the click position nearest to pos. STUTTER and Chop have fixed steps;
// CRUSH and Morph FX take every position.
inline int Nearest(const int *at, int steps, int m) {
  int best = 0;
  for (int z = 1; z <= steps; ++z)
    if ((at[z] > m ? at[z] - m : m - at[z]) < (at[best] > m ? at[best] - m : m - at[best])) best = z;
  return at[best];
}
inline int GlitchSnap(int pos) { return pos <= 0 ? ClampI(pos, -100, 0) : Nearest(kStutterAt, kStutterSteps, ClampI(pos, 0, 100)); }
inline int ChopSnap(int pos) {
  return pos < 0 ? -Nearest(kPongAt, kPongSteps, ClampI(-pos, 0, 100)) : Nearest(kJumpAt, kJumpSteps, ClampI(pos, 0, 100));
}

// Space: the fourth set, stacked on the other three. Below 0 is PLATE: from a short splash
// to a long tail, the reverb mix rising to at least 55 % and the decay from 15 to at least 92. Above 0
// is GATED, five clicks: a dense plate (decay at least 85, mix at least 50) that opens on each drum
// hit and shuts after 1/16, 1/8, 1/4, 1/2 or 1 bar. Room (the random button) changes size and tone.
constexpr int kGateSteps = kGateDivs - 1;
constexpr int kGateAt[kGateSteps + 1] = { 0, 20, 40, 60, 80, 100 };
inline int SpaceZone(int pos) {          // 0 = clean or PLATE, 1..5 = GATED 1/16 .. 1 bar
  if (pos <= 0) return 0;
  int z = 1;
  while (z < kGateSteps && pos > kGateAt[z]) ++z;
  return z;
}
inline int SpaceStep(int pos, int dir) {
  if (pos < 0 || (pos == 0 && dir < 0)) return MorphStep(pos, dir);
  return kGateAt[ClampI(SpaceZone(pos) + (dir > 0 ? 1 : -1), 0, kGateSteps)];
}
inline int SpaceSnap(int pos) { return pos <= 0 ? ClampI(pos, -100, 0) : Nearest(kGateAt, kGateSteps, ClampI(pos, 0, 100)); }
struct Room { int size = -1, tone = -1; };   // -1 = the FX page's
inline Params Space(Params p, int pos, const Room &r = Room()) {
  if (r.size >= 0) p.rv_size = r.size;
  if (r.tone >= 0) p.rv_tone = r.tone;
  const int m = ClampI(pos < 0 ? -pos : pos, 0, 100);
  if (m == 0) return p;
  if (pos < 0) {
    const int a = MorphCurve(m);
    const int mix = p.rv_mix > 55 ? p.rv_mix : 55, top = p.rv_decay > 92 ? p.rv_decay : 92;
    p.rv_mix = p.rv_mix + ((mix - p.rv_mix) * a + 500) / 1000;
    p.rv_decay = 15 + ((top - 15) * a + 500) / 1000;
  } else {
    p.rv_gate = SpaceZone(m);
    if (p.rv_decay < 85) p.rv_decay = 85;
    if (p.rv_mix < 50) p.rv_mix = 50;
  }
  return p;
}

// Small seeded random numbers for the random buttons.
struct Dice {
  uint32_t x;
  int operator()(int lo, int hi) {
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return lo + (int)((x >> 8) % (uint32_t)(hi - lo + 1));
  }
};

inline Grit RandomGrit(uint32_t seed) {
  Dice pick{ seed * 2654435761u + 7u };
  Grit g;
  g.rate = pick(8, 24);
  g.bits = pick(4, 8);
  g.reso = pick(50, 85);
  g.triplet = pick(0, 2) == 0;
  return g;
}

// Soft drive. g = 0 is exactly the input; a half-scale peak stays at half scale at any g.
inline float Dirt(float v, float g) { return v * (1.f + 0.5f * g) / (1.f + g * (v < 0.f ? -v : v)); }

// A random flavour from a seed, kept inside limits that stay musical and can't run away.
inline Room RandomRoom(uint32_t seed) {
  Dice pick{ seed * 2654435761u + 5u };
  Room r;
  r.size = pick(30, 100);
  r.tone = pick(20, 80);
  return r;
}

inline Flavour RandomFlavour(uint32_t seed) {
  Dice pick{ seed * 2654435761u + 1u };
  Flavour f;
  f.reso = pick(40, 88);
  f.send = pick(50, 90);
  f.feedback = pick(60, 88);
  f.echo_div = pick(0, kEchoDivs - 1);
  return f;
}

// Cutoff in Hz for a filter setting. Exponential, so each step sounds even.
inline float CutoffHz(float k) {
  if (k < 0.f) return 18000.f * powf(60.f / 18000.f, -k / 100.f);
  return 20.f * powf(6000.f / 20.f, k / 100.f);
}

// Untouched below 0.9, then bends smoothly and never passes 1.0.
inline float SoftKnee(float x) {
  const float t = 0.9f;
  float a = x < 0.f ? -x : x;
  if (a <= t) return x;
  float over = (a - t) / (1.f - t);
  float y = t + (1.f - t) * (over / (1.f + over));
  return x < 0.f ? -y : y;
}

// Samples stored as 16-bit. Truncating toward zero lets echo tails die away completely.
inline int16_t Pack16(float x) {
  if (x > 1.f) x = 1.f;
  if (x < -1.f) x = -1.f;
  return (int16_t)(x * 32767.f);
}
inline float Unpack16(int16_t v) { return v * (1.f / 32767.f); }

// Length in samples for a note value, halved until it fits (so it stays in time).
inline int FitSamples(float seconds, float sr, int limit) {
  int n = (int)(seconds * sr + 0.5f);
  while (n > limit && n > 32) n /= 2;
  if (n > limit) n = limit;
  return n < 16 ? 16 : n;
}

// The plate reverb: Jon Dattorro's plate (J. Audio Eng. Soc. 45/9, 1997), mono in, stereo
// out. Four input diffusers feed a figure-of-eight tank of two halves (a modulated allpass, a delay,
// a damping low-pass, an allpass, a delay); the outputs are taps across both halves. Lengths are
// Dattorro's, given at 29761 Hz and scaled to the sample rate and Size. Every line is 16-bit in one
// buffer (PSRAM when fitted), the pre-delay too.
constexpr int kPlateLines = 12, kPlateTaps = 14, kPlateExcursion = 16;
// Dattorro's lengths at 29761 Hz: 4 input diffusers, then the tank's left half (allpass, delay,
// allpass, delay) and its right half.
static const int16_t kPlateLen[kPlateLines] FX_FLASH = { 142, 107, 379, 277, 672, 4453, 1800, 3720, 908, 4217, 2656, 3163 };
// Dattorro's output taps at 29761 Hz (line, sign, samples back): seven for the left, then seven for the right.
struct PlateTap { uint8_t line; int8_t sign; int16_t at; };
static const PlateTap kPlateTap[kPlateTaps] FX_FLASH = {
  {9, 1, 266}, {9, 1, 2974}, {10, -1, 1913}, {11, 1, 1996}, {5, -1, 1990}, {6, -1, 187}, {7, -1, 1066},
  {5, 1, 353}, {5, 1, 3627}, {6, -1, 1228}, {7, 1, 2673}, {9, -1, 2111}, {10, -1, 335}, {11, -1, 121} };

class Plate {
public:
  // Samples needed at sample rate sr: every line at Size 100, plus a pre-delay of 1/16 at 40 BPM.
  static int BufferSamples(float sr) {
    int n = 0;
    for (int i = 0; i < kPlateLines; ++i) n += LineLen(i, sr / 29761.f);
    return n + (int)(0.375f * sr) + 4;
  }
  void Init(float sr) {
    sr_ = sr; k_ = sr / 29761.f;
    lfo_w_ = 6.2831853f * 0.6f / sr;                  // tank modulation, 0.6 Hz
    for (int t = 0; t < kPlateTaps; ++t) { tap_line_[t] = kPlateTap[t].line; tap_neg_[t] = kPlateTap[t].sign < 0; }
  }
  void SetBuffer(int16_t *buf, int len) {
    buf_ = nullptr;
    if (!buf || len < BufferSamples(sr_)) return;
    int at = 0;
    for (int i = 0; i < kPlateLines; ++i) { line_[i].off = at; line_[i].len = LineLen(i, k_); at += line_[i].len; }
    pre_off_ = at; pre_len_ = len - at;
    buf_ = buf; total_ = len;
    Clear();
  }
  bool ready() const { return buf_ != nullptr; }
  FLASHMEM void Clear() {
    if (buf_) memset(buf_, 0, total_ * sizeof(int16_t));
    for (auto &l : line_) l.w = 0;
    pre_w_ = 0; bw_ = 0.f; damp_[0] = damp_[1] = 0.f; last_[0] = last_[1] = 0.f;
    lfo_s_ = 0.f; lfo_c_ = 1.f; clear_at_ = total_;
  }
  // While the reverb is off: wipe the buffer a slice at a time, so it starts silent next time.
  FLASHMEM void Wipe(int n) {
    if (!buf_ || clear_at_ >= total_) return;
    const int m = total_ - clear_at_ < n ? total_ - clear_at_ : n;
    memset(buf_ + clear_at_, 0, m * sizeof(int16_t));
    clear_at_ += m;
    if (clear_at_ >= total_) { bw_ = damp_[0] = damp_[1] = last_[0] = last_[1] = 0.f; }
  }
  void Dirty() { clear_at_ = 0; }
  bool wiped() const { return clear_at_ >= total_; }
  int pre_max() const { return pre_len_ - 2; }

  // Chunk settings: size 0.5..1, decay 0..1 per pass, damping 0..1, bandwidth 0..1, pre in samples.
  FLASHMEM void Set(float size, float decay, float damping, float bandwidth, int pre) {
    for (int i = 0; i < kPlateLines; ++i) cur_[i] = (int)(kPlateLen[i] * k_ * size);
    exc_ = (float)kPlateExcursion * k_ * size;
    for (int t = 0; t < kPlateTaps; ++t) tap_[t] = (int)(kPlateTap[t].at * k_ * size) + 1;
    decay_ = decay; damping_ = damping; bandwidth_ = bandwidth;
    pre_ = pre < 0 ? 0 : (pre > pre_max() ? pre_max() : pre);
  }
  // One sample in, one stereo pair out. In flash (FLASHMEM) like the screen code: RAM1 has no room
  // to spare, and the cache holds this loop while the audio block runs.
  FX_SLOW void Process(float in, float &ol, float &orr) {
    // pre-delay and input bandwidth
    int16_t *pb = buf_ + pre_off_;
    pb[pre_w_] = Round16(in);
    int pr = pre_w_ - pre_; if (pr < 0) pr += pre_len_;
    float x = pre_ ? Unpack16(pb[pr]) : in;
    if (++pre_w_ >= pre_len_) pre_w_ = 0;
    bw_ += (x - bw_) * bandwidth_;
    x = bw_;
    // input diffusers
    x = Allpass(0, x, 0.75f);
    x = Allpass(1, x, 0.75f);
    x = Allpass(2, x, 0.625f);
    x = Allpass(3, x, 0.625f);
    // the tank, two halves each feeding the other
    lfo_s_ += lfo_w_ * lfo_c_; lfo_c_ -= lfo_w_ * lfo_s_;
    const float mod[2] = { lfo_s_, lfo_c_ };
    float half[2];
    for (int h = 0; h < 2; ++h) {
      const int b = 4 + h * 4;                    // its four lines: allpass, delay, allpass, delay
      float v = SoftKnee(x + decay_ * last_[1 - h]);
      v = ModAllpass(b, v, -0.7f, exc_ * (1.f + mod[h]));
      v = Delay(b + 1, v);
      damp_[h] += (v - damp_[h]) * (1.f - damping_);
      v = Allpass(b + 2, damp_[h] * decay_, 0.5f);
      half[h] = Delay(b + 3, v);
    }
    last_[0] = half[0]; last_[1] = half[1];
    // output taps: left from the right half and back, right the other way round
    float o[2] = { 0.f, 0.f };
    for (int t = 0; t < kPlateTaps; ++t) {
      const float v = Unpack16(*At(tap_line_[t], tap_[t]));
      o[t >= kPlateTaps / 2] += tap_neg_[t] ? -v : v;
    }
    ol = 0.6f * o[0]; orr = 0.6f * o[1];
  }
  // Once a chunk: a broken value never stays in the tank.
  void Check() {
    if (!isfinite(bw_) || !isfinite(damp_[0]) || !isfinite(damp_[1]) || !isfinite(last_[0]) || !isfinite(last_[1]))
      bw_ = damp_[0] = damp_[1] = last_[0] = last_[1] = 0.f;
  }

private:
  struct Line { int off = 0, len = 0, w = 0; };
  // A line holds its longest length (Size 100) and the tank allpasses' swing, with room to spare.
  static int LineLen(int i, float k) { return (int)((kPlateLen[i] + kPlateExcursion * 2) * k) + 4; }
  int16_t *At(int i, int back) {                  // `back` samples before the write head of line i
    Line &l = line_[i];
    int r = l.w - back; if (r < 0) r += l.len;
    return buf_ + l.off + r;
  }
  void Write(int i, float v) { Line &l = line_[i]; buf_[l.off + l.w] = Round16(v); if (++l.w >= l.len) l.w = 0; }
  // Rounded, not truncated like the echo's Pack16: a long tail circulates through many writes, and
  // truncating each one would choke it early. Under two steps it is dropped, so the tail still ends
  // in silence (about -84 dB) instead of hissing round the tank for ever.
  static int16_t Round16(float x) {
    if (x > 1.f) x = 1.f;
    if (x < -1.f) x = -1.f;
    const float v = x * 32767.f;
    return (v < 2.f && v > -2.f) ? 0 : (int16_t)(v + (v < 0.f ? -0.5f : 0.5f));
  }
  float Delay(int i, float v) { const float out = Unpack16(*At(i, cur_[i])); Write(i, v); return out; }
  float Allpass(int i, float v, float g) {
    const float d = Unpack16(*At(i, cur_[i]));
    const float w = v - g * d;
    Write(i, w);
    return d + g * w;
  }
  float ModAllpass(int i, float v, float g, float exc) {   // the tank's allpasses wander a little
    const float back = (float)cur_[i] + exc;
    const int n = (int)back;
    const float f = back - (float)n;
    const float a = Unpack16(*At(i, n)), b = Unpack16(*At(i, n + 1));
    const float d = a + (b - a) * f;
    const float w = v - g * d;
    Write(i, w);
    return d + g * w;
  }

  float sr_ = 48000.f, k_ = 1.6f, exc_ = 16.f;
  int tap_[kPlateTaps] = {};
  uint8_t tap_line_[kPlateTaps] = {};
  bool tap_neg_[kPlateTaps] = {};
  float decay_ = 0.5f, damping_ = 0.3f, bandwidth_ = 0.9f;
  float bw_ = 0.f, damp_[2] = {0, 0}, last_[2] = {0, 0};
  float lfo_w_ = 0.f, lfo_s_ = 0.f, lfo_c_ = 1.f;
  Line line_[kPlateLines];
  int cur_[kPlateLines] = {};
  int16_t *buf_ = nullptr;
  int total_ = 0, pre_off_ = 0, pre_len_ = 2, pre_w_ = 0, pre_ = 0, clear_at_ = 0;
};

class Core {
public:
  static constexpr int kChunk = 16;          // filter is retuned this often

  void Init(float sample_rate) {
    sr_ = sample_rate;
    smooth_ = 1.f - expf(-1.f / (0.020f * sr_));  // about 20 ms glide
    fast_ = 1.f / (0.004f * sr_);                 // 4 ms straight-line fades
    glide_ = 1.f - expf(-1.f / (0.120f * sr_));   // echo time bends like tape
    low_c_ = 1.f - expf(-6.2831853f * 150.f / sr_);
    lp_c_ = 1.f - expf(-6.2831853f * 3500.f / sr_);
    plate_.Init(sr_);
    gate_open_ = 1.f / (0.001f * sr_);
    gate_close_ = 1.f / (0.006f * sr_);
    Reset();
  }

  // echo: mono samples. rep: stereo, so it holds 2 * rep_frames samples.
  void SetBuffers(int16_t *echo, int echo_len, int16_t *rep, int rep_frames) {
    echo_ = echo; echo_len_ = echo ? echo_len : 0;
    rep_ = rep; rep_frames_ = rep ? rep_frames : 0;
  }
  // The reverb's buffer: Plate::BufferSamples(sample rate) samples, or none (no reverb).
  void SetReverb(int16_t *buf, int len) { plate_.SetBuffer(buf, len); }
  bool has_reverb() const { return plate_.ready(); }

  // Only call while audio is not being processed.
  void Reset() {
    for (int c = 0; c < 2; ++c) ic1_[c] = ic2_[c] = 0.f;
    k_ = 0.f; r_ = 0.f; drive_ = 0.f; crush_ = 0.f; env_ = 0.f; since_hit_ = kNoHit; anchored_ = false; lock_ = -1;
    ResetCrush();
    ResetDark();
    dark_ = 0.f;
    chop_scan_ = 0;
    level_ = 1.f; wet_ = 0.f; on_ = 1.f; highpass_ = false;
    send_ = 0.f; elevel_ = 0.f; fb_ = 0.f; knee_ = 0.f; delay_ = 0.f; hp_ = lp_ = 0.f;
    echo_w_ = rep_w_ = 0; filled_ = 0; rep_mix_ = 0.f; looping_ = false;
    if (echo_) memset(echo_, 0, echo_len_ * sizeof(int16_t));
    if (rep_) memset(rep_, 0, rep_frames_ * 2 * sizeof(int16_t));
    plate_.Clear();
    rmix_ = 0.f; rsize_ = -1.f; rv_env_ = 0.f; gate_g_ = 1.f; gate_left_ = 0; since_gate_ = kNoHit; rlow1_ = rlow2_ = 0.f;
    rv_quiet_ = kNoHit; rv_running_ = false;
    in_peak = out_peak = 0.f;
    clipped = false;
  }

  // Processes n samples in place.
  void Process(float *l, float *r, int n, const Params &pin, const Live &live = Live()) {
    Params p = pin;
    Clamp(p);
    const float level_t = p.level * 0.01f;
    const float on_t = p.bypass ? 0.f : 1.f;
    const float send_t = live.throwing ? 1.f : p.send * 0.01f;
    const float elevel_t = p.echo_level * 0.01f;
    const float fb_t = p.feedback * 0.01f;

    float delay_t = 0.f;
    if (echo_) delay_t = (float)FitSamples(live.beat_s * kEchoBeats[p.echo_div], sr_, echo_len_ - 4);
    if (delay_ == 0.f) delay_ = delay_t;

    // the repeat gate wins over STUTTER and Chop. With STUTTER on, Chop only shapes STUTTER's loop.
    // Chop's lengths are whole 1/32 notes (unit), so a JUMP always lands on its own grid.
    const bool stutter = !live.repeating && p.stutter > 0.f;
    const bool chop = !live.repeating && (p.chop_pong || p.chop_jump);
    const bool chop_alone = chop && !stutter;
    const bool want_loop = live.repeating || stutter || chop;
    const int unit = rep_ ? FitSamples(live.beat_s * 0.125f, sr_, rep_frames_ / 8) : 0;
    const int beat_len = rep_ ? FitSamples(live.beat_s, sr_, rep_frames_) : 0;
    const bool rev = stutter ? p.stutter_rev : (chop ? false : p.reverse);
    // rep_want: the length asked for. grow_to: how far a loop held on a hit keeps recording past it
    // (one beat for STUTTER, Chop's longest length on its own), so longer lengths fit as it plays.
    int rep_want = 0, grow_to = beat_len;
    if (rep_) {
      if (!stutter && !chop) rep_want = FitSamples(live.beat_s * kRepeatBeats[p.repeat_div], sr_, rep_frames_);
      else if (stutter) rep_want = FitSamples(live.beat_s * p.stutter, sr_, rep_frames_);
      else {
        rep_want = unit * (p.chop_pong ? PongUnits(p.chop_pong) : JumpLo(p.chop_jump));
        grow_to = unit * (p.chop_pong ? PongUnits(p.chop_pong) : JumpHi(p.chop_jump));
        if (grow_to > rep_frames_) grow_to = rep_frames_;
      }
    }
    // R1/2 and R1 bar reverse the newest audio; everything else on STUTTER or Chop holds a hit
    const bool long_grab = stutter && p.stutter > 1.01f;
    const bool grab_hit = (stutter || chop) && !long_grab;
    const float env_fall = 1.f - 1.f / (0.030f * sr_);
    const int hit_gap = (int)(0.050f * sr_);
    int gate_len = 0;
    const bool reverb = ReverbBlock(p, live, n, gate_len);

    for (int start = 0; start < n; start += kChunk) {
      const int len = (n - start) < kChunk ? (n - start) : kChunk;
      // glide the knobs once per chunk
      const float chunk_smooth = 1.f - powf(1.f - smooth_, (float)len);
      float k_next = k_ + (p.filter - k_) * chunk_smooth;
      // always stop on zero when changing side, so low-pass and high-pass swap while silent
      if (k_ * k_next < 0.f || fabsf(k_next) < 0.01f) k_next = 0.f;
      k_ = k_next;
      if (k_ > 0.f) highpass_ = true;
      else if (k_ < 0.f) highpass_ = false;
      r_ += (p.reso - r_) * chunk_smooth;
      drive_ += (p.drive * 0.01f - drive_) * chunk_smooth;
      if (p.drive == 0 && drive_ < 0.001f) drive_ = 0.f;   // back to exactly clean
      const float grit = 6.f * drive_ * drive_;

      float fc = k_ == 0.f ? (highpass_ ? 20.f : 18000.f) : CutoffHz(k_);
      if (fc > 0.45f * sr_) fc = 0.45f * sr_;
      const float g = tanf(3.14159265f * fc / sr_);
      const float q = 0.707f * powf(8.f / 0.707f, r_ * 0.01f);
      const float d = 1.f / q;
      const float a1 = 1.f / (1.f + g * (g + d));
      const float a2 = g * a1;
      const float a3 = g * a2;

      // the filter fades in over the first 5 steps either side of OFF
      float wet_t = fabsf(k_) / 5.f;
      if (wet_t > 1.f) wet_t = 1.f;
      const float wet_step = (wet_t - wet_) / (float)len;

      // ---- DARK weight for this chunk ----
      dark_ += (p.dark * 0.001f - dark_) * chunk_smooth;
      if (p.dark == 0 && dark_ < 0.002f && dark_ != 0.f) { dark_ = 0.f; ResetDark(); }
      float fizz_c = 0.f, fizz_mix = 0.f, echo_lp_c = lp_c_;
      if (dark_ > 0.f) {
        fizz_c = 1.f - expf(-6.2831853f * 18000.f * powf(1200.f / 18000.f, dark_) / sr_);
        echo_lp_c = 1.f - expf(-6.2831853f * 3500.f * powf(800.f / 3500.f, dark_) / sr_);
        fizz_mix = dark_ * 20.f > 1.f ? 1.f : dark_ * 20.f;
      }

      // ---- crush settings for this chunk ----
      crush_ += (p.crush * 0.001f - crush_) * chunk_smooth;
      if (p.crush == 0 && crush_ < 0.002f && crush_ != 0.f) { crush_ = 0.f; ResetCrush(); }
      float hold_step = 1.f, bit_step = 0.f, c1 = 0.f, c2 = 0.f, c3 = 0.f, cd = 1.f, cmix = 0.f;
      if (crush_ > 0.f) {
        const float a = crush_;
        hold_step = 1.f / (1.f + (p.crush_rate - 1) * a * a);
        bit_step = powf(2.f, 1.f - (16.f - (16 - p.crush_bits) * a));
        const float top = a > 0.5f ? (a - 0.5f) * 2.f : 0.f;       // squelch over the upper half
        float cf = 18000.f * powf(700.f / 18000.f, a * a) * (1.f + 3.f * top * (env_ > 1.f ? 1.f : env_));
        if (cf > 0.4f * sr_) cf = 0.4f * sr_;
        const float cg = tanf(3.14159265f * cf / sr_);
        cd = 1.f / (0.707f * powf(8.f / 0.707f, p.crush_reso * 0.01f * top));
        c1 = 1.f / (1.f + cg * (cg + cd));
        c2 = cg * c1;
        c3 = cg * c2;
        cmix = a * 20.f > 1.f ? 1.f : a * 20.f;                    // fades in over the first clicks
      }

      // from 65 % of CRUSH a low-pass closes, taming the top end it creates
      const float cut_from = MorphCurve(65) * 0.001f;
      float cut_c = 0.f, cut_mix = 0.f;
      if (crush_ > cut_from) {
        const float t = (crush_ - cut_from) / (1.f - cut_from);
        cut_c = 1.f - expf(-6.2831853f * 12000.f * powf(2000.f / 12000.f, t) / sr_);
        cut_mix = t * 4.f > 1.f ? 1.f : t * 4.f;
      }

      // start a repeat once enough audio has been recorded. STUTTER holds on to the last drum
      // hit, so later hits don't move it, and starts as soon as there is one loop's worth after
      // it; with no recent hit it takes the newest audio. Chop on its own holds the loudest hit of
      // the last beat, or the first sound after a silent beat.
      if (!grab_hit) lock_ = -1;
      if (!chop_alone) chop_scan_ = 0;
      if (rep_ && want_loop && !looping_ && rep_mix_ == 0.f) {
        if (grab_hit && lock_ < 0) {
          if (!chop_alone) { if (since_hit_ + kPreHit <= filled_) lock_ = since_hit_ + kPreHit; }
          else if (chop_scan_ == 0) {          // once: the loudest hit of the last beat, else wait for sound
            const int age = LoudestHit(beat_len);
            chop_scan_ = 1;
            if (age >= 0) lock_ = age + kPreHit <= filled_ ? age + kPreHit : filled_;
          }
        }
        // a long reverse, and Chop on its own, start once a beat is there (playing what they have,
        // halved to fit) and grow as they play
        const int need = long_grab || chop_alone ? (rep_want < beat_len ? rep_want : beat_len) : rep_want;
        if (lock_ >= 0 ? lock_ >= need : !chop_alone && filled_ >= need) {
          looping_ = true;
          anchored_ = lock_ >= 0;
          loop_end_ = rep_w_;
          loop_max_ = anchored_ ? lock_ : filled_;
          loop_len_ = rep_want;
          while (loop_len_ > loop_max_ && loop_len_ > 32) loop_len_ /= 2;
          loop_start_ = rep_w_ - loop_max_;
          if (loop_start_ < 0) loop_start_ += rep_frames_;
          loop_pos_ = 0;
          loop_rev_ = rev;
          chop_n_ = 0; chop_at_ = 0; chop_rng_ = p.chop_seed * 2654435761u + 3u;
        }
      }

      for (int i = start; i < start + len; ++i) {
        wet_ += wet_step;
        Glide(level_, level_t);
        Glide(on_, on_t);
        Glide(send_, send_t);
        Glide(elevel_, elevel_t);
        Glide(fb_, fb_t);   // a jump here would come back later as a tick in the echo

        const float raw[2] = { l[i], p.mono ? l[i] : r[i] };
        float x[2] = { raw[0], raw[1] };
        const float al = fabsf(raw[0]), ar = fabsf(raw[1]);
        const float peak = al > ar ? al : ar;

        // ---- hit finder (for STUTTER and the squelch) ----
        if (rep_ && !looping_) {
          if (since_hit_ < kNoHit) ++since_hit_;
          if (peak > env_ * 2.f + 0.1f && since_hit_ > hit_gap) since_hit_ = 0;
          // Chop on its own found only quiet in the last beat: the first sound from now on is its hit
          if (chop_scan_ == 1 && lock_ < 0 && peak >= kSound) lock_ = filled_ < kPreHit ? filled_ : kPreHit;
        }
        env_ = peak > env_ ? peak : env_ * env_fall;

        // ---- break repeat ----
        if (looping_) {
          rep_mix_ += want_loop ? fast_ : -fast_;
          if (rep_mix_ > 1.f) rep_mix_ = 1.f;
          if (rep_mix_ <= 0.f) { rep_mix_ = 0.f; looping_ = false; filled_ = 0; since_hit_ = kNoHit; lock_ = -1; chop_scan_ = 0; }
          if (looping_) {
            int edge = loop_pos_ < loop_len_ - 1 - loop_pos_ ? loop_pos_ : loop_len_ - 1 - loop_pos_;
            const int fade = loop_len_ / 4 < 64 ? loop_len_ / 4 : 64;
            const float gain = edge >= fade ? 1.f : (float)edge / (float)fade;
            const int at = loop_rev_ ? loop_len_ - 1 - loop_pos_ : loop_pos_;
            // a hit loop counts from the hit, the others back from the newest audio
            int idx = anchored_ ? loop_start_ + at : loop_end_ - loop_len_ + at;
            if (idx < 0) idx += rep_frames_;
            if (idx >= rep_frames_) idx -= rep_frames_;
            for (int c = 0; c < 2; ++c) {
              const float s = Unpack16(rep_[2 * idx + c]) * gain;
              x[c] += (s - x[c]) * rep_mix_;
            }
            if (++loop_pos_ >= loop_len_) {        // new length or direction only at the seam
              loop_pos_ = 0;
              if (long_grab) {                       // R1/2 and R1 bar: the newest audio again, so a
                anchored_ = false;                   // loop that started short grows to its length
                loop_end_ = rep_w_;
                loop_max_ = filled_;
              }
              int want = rep_want;
              bool dir = rev;
              if (chop && unit > 0) {
                chop_at_ = (chop_at_ + (loop_len_ + unit / 2) / unit) & 0xFFFF;   // where the next loop starts, in 1/32 notes
                ++chop_n_;
                if (p.chop_pong) dir = rev != (((chop_n_ / (stutter ? PongTurn(p.chop_pong) : 1)) & 1) != 0);
                else {                                // JUMP: a new length from the band, on this grid
                  int fit[6], n = 0;
                  for (int u = JumpLo(p.chop_jump); u <= JumpHi(p.chop_jump); u <<= 1)
                    if (chop_at_ % u == 0) fit[n++] = u;
                  if (n == 0) {                       // off the band's grid: the longest shorter length on it
                    int u = JumpLo(p.chop_jump);
                    while (chop_at_ % u) u >>= 1;
                    fit[n++] = u;
                  }
                  want = unit * fit[NextChop() % (uint32_t)n];
                  dir = (NextChop() & 1) != 0;
                }
              }
              while (want > loop_max_ && want > 32) want /= 2;
              loop_len_ = want;
              loop_rev_ = dir;
            }
          }
        }
        // a hit loop keeps recording up to grow_to past its hit, and R1/2 or R1 bar until it has
        // its whole length, so longer lengths fit at the next seam
        if (rep_ && (!looping_ || (anchored_ ? loop_max_ < grow_to : long_grab && loop_max_ < rep_want))) {
          if (looping_) ++loop_max_;
          else if (lock_ >= 0) ++lock_;
          rep_[2 * rep_w_] = Pack16(raw[0]);
          rep_[2 * rep_w_ + 1] = Pack16(raw[1]);
          if (++rep_w_ >= rep_frames_) rep_w_ = 0;
          if (filled_ < rep_frames_) ++filled_;
        }

        // ---- filter ----
        float y[2];
        for (int c = 0; c < 2; ++c) {
          const float v0 = x[c];
          const float v3 = v0 - ic2_[c];
          const float v1 = a1 * ic1_[c] + a2 * v3;
          const float v2 = ic2_[c] + a2 * ic1_[c] + a3 * v3;
          ic1_[c] = 2.f * v1 - ic1_[c];
          ic2_[c] = 2.f * v2 - ic2_[c];
          const float filt = highpass_ ? (v0 - d * v1 - v2) : v2;
          y[c] = wet_ < 0.0001f ? v0 : v0 + (SoftKnee(filt) - v0) * wet_;
        }

        // ---- dirt (after the filter, so the filter cannot strip it off again) ----
        if (grit > 0.f)
          for (int c = 0; c < 2; ++c) y[c] = Dirt(y[c], grit);

        // ---- DARK weight: take the fizz off, push the low end ----
        if (dark_ > 0.f)
          for (int c = 0; c < 2; ++c) {
            fizz_[c] += (y[c] - fizz_[c]) * fizz_c;
            low_[c] += (fizz_[c] - low_[c]) * low_c_;
            y[c] += (SoftKnee(fizz_[c] + low_[c] * 0.45f * dark_) - y[c]) * fizz_mix;
          }
        else
          for (int c = 0; c < 2; ++c) fizz_[c] = y[c];   // so switching DARK in does not start from silence

        // ---- crush and squelch ----
        if (crush_ > 0.f) {
          phase_ += hold_step;
          const bool take = phase_ >= 1.f;
          if (take) phase_ -= 1.f;
          for (int c = 0; c < 2; ++c) {
            if (take) held_[c] = bit_step * floorf(y[c] / bit_step + 0.5f);
            const float v3 = held_[c] - cr2_[c];
            const float v1 = c1 * cr1_[c] + c2 * v3;
            const float v2 = cr2_[c] + c2 * cr1_[c] + c3 * v3;
            cr1_[c] = 2.f * v1 - cr1_[c];
            cr2_[c] = 2.f * v2 - cr2_[c];
            float wet = SoftKnee(v2);
            if (cut_mix > 0.f) {
              cl1_[c] += (wet - cl1_[c]) * cut_c;
              cl2_[c] += (cl1_[c] - cl2_[c]) * cut_c;
              wet += (cl2_[c] - wet) * cut_mix;
            } else cl1_[c] = cl2_[c] = wet;          // ready to fade in without a jump
            if (p.clean_kick) {                       // Clean kick: what CRUSH changes, high-passed (two
              const float e = wet - y[c];             // one-pole steps at 150 Hz), so the lows stay as they were
              kick1_[c] += (e - kick1_[c]) * low_c_;
              const float h = e - kick1_[c];
              kick2_[c] += (h - kick2_[c]) * low_c_;
              wet = y[c] + h - kick2_[c];
            } else kick1_[c] = kick2_[c] = 0.f;
            y[c] += (wet - y[c]) * cmix;
          }
        }

        // ---- dub echo (mono, added to both sides) ----
        float wet = 0.f;                          // the loudest effect added this sample
        if (echo_) {
          delay_ += (delay_t - delay_) * glide_;
          float pos = (float)echo_w_ - delay_;
          if (pos < 0.f) pos += (float)echo_len_;
          int a = (int)pos;
          const float frac = pos - (float)a;
          if (a >= echo_len_) a -= echo_len_;
          const int b = a + 1 >= echo_len_ ? 0 : a + 1;
          float e = Unpack16(echo_[a]) + (Unpack16(echo_[b]) - Unpack16(echo_[a])) * frac;

          hp_ += (e - hp_) * low_c_;                // thin the lows of each repeat
          lp_ += ((e - hp_) - lp_) * echo_lp_c;     // and soften the highs
          const float back = lp_ * fb_ + (y[0] + y[1]) * 0.5f * send_;
          echo_[echo_w_] = Pack16(SoftKnee(back));
          if (++echo_w_ >= echo_len_) echo_w_ = 0;

          wet = e * elevel_;
          for (int c = 0; c < 2; ++c) y[c] += wet;
        }

        // ---- plate reverb, fed by the drums and the echo ----
        if (reverb) {
          float rv[2];
          const float rg = ReverbSample((y[0] + y[1]) * 0.5f, peak, gate_len, env_fall, hit_gap, rv);
          for (int c = 0; c < 2; ++c) y[c] += rv[c] * rg;
          if (fabsf(rv[0] * rg) > fabsf(wet)) wet = rv[0] * rg;
        }

        // gentle limiting only while echoes or the reverb are sounding
        knee_ += (fabsf(wet) > 0.001f ? fast_ : -fast_ * 0.05f);
        knee_ = knee_ > 1.f ? 1.f : (knee_ < 0.f ? 0.f : knee_);
        if (knee_ > 0.f)
          for (int c = 0; c < 2; ++c) y[c] += (SoftKnee(y[c]) - y[c]) * knee_;

        float out[2];
        for (int c = 0; c < 2; ++c) {
          const float done = y[c] * level_;
          out[c] = on_ == 1.f ? done : raw[c] + (done - raw[c]) * on_;

          const float ai = fabsf(raw[c]);
          if (ai > in_peak) in_peak = ai;
          if (ai >= 0.999f) clipped = true;
          const float ao = fabsf(out[c]);
          if (ao > out_peak) out_peak = ao;
          if (ao >= 0.999f) clipped = true;
          if (ao > 1.f) out[c] = out[c] > 0.f ? 1.f : -1.f;
        }
        l[i] = out[0];
        r[i] = out[1];
      }
      wet_ = wet_t;
      // never let a broken value stay in the filters
      for (int c = 0; c < 2; ++c)
        if (!isfinite(ic1_[c]) || !isfinite(ic2_[c])) ic1_[c] = ic2_[c] = 0.f;
      if (!isfinite(hp_) || !isfinite(lp_)) hp_ = lp_ = 0.f;
      for (int c = 0; c < 2; ++c)
        if (!isfinite(cr1_[c]) || !isfinite(cr2_[c])) ResetCrush();
    }
  }

  // Meters: highest level since the last call to ClearMeters().
  volatile float in_peak = 0.f, out_peak = 0.f;
  volatile bool clipped = false;
  void ClearMeters() { in_peak = 0.f; out_peak = 0.f; }
  bool looping() const { return looping_; }
  int loop_length() const { return loop_len_; }
  bool loop_reversed() const { return loop_rev_; }
  int chop_start() const { return chop_at_; }   // where the loop playing now began, in 1/32 notes (Chop, mod 65536)
  int rep_frames() const { return rep_frames_; }
  float sample_rate() const { return sr_; }

private:
  static constexpr int kNoHit = 1 << 28;
  static constexpr int kPreHit = 64;         // keep the front of the hit
  void ResetDark() { fizz_[0] = fizz_[1] = low_[0] = low_[1] = 0.f; }
  void ResetCrush() {
    phase_ = 1.f;
    for (int c = 0; c < 2; ++c) held_[c] = cr1_[c] = cr2_[c] = cl1_[c] = cl2_[c] = kick1_[c] = kick2_[c] = 0.f;
  }
  void Glide(float &v, float target) const {
    v += (target - v) * smooth_;
    if (fabsf(target - v) < 0.0005f) v = target;
  }

  float sr_ = 48000.f, smooth_ = 0.002f, fast_ = 0.005f, glide_ = 0.0002f;
  float low_c_ = 0.02f, lp_c_ = 0.4f;          // one-pole steps: 150 Hz and 3.5 kHz
  float ic1_[2] = {0, 0}, ic2_[2] = {0, 0};
  float k_ = 0.f, r_ = 0.f, level_ = 1.f, wet_ = 0.f, on_ = 1.f;
  bool highpass_ = false;
  float drive_ = 0.f;
  float dark_ = 0.f, fizz_[2] = {0, 0}, low_[2] = {0, 0};
  float kick1_[2] = {0, 0}, kick2_[2] = {0, 0};   // Clean kick high-pass
  float crush_ = 0.f, phase_ = 1.f, held_[2] = {0, 0}, cr1_[2] = {0, 0}, cr2_[2] = {0, 0};
  float cl1_[2] = {0, 0}, cl2_[2] = {0, 0};      // CRUSH low-pass
  float env_ = 0.f;
  int since_hit_ = kNoHit;
  // Chop on its own: 0 = not looked yet, 1 = looked (lock_ < 0: it waits for the first sound)
  int chop_scan_ = 0;
  static constexpr float kSound = 0.03f;      // quieter than this (-30 dB) is silence to Chop
  // Samples back from the newest audio to where the loudest hit of the last `window` samples begins
  // (the earliest sample within 30 ms before its peak that is over a tenth of the peak), or -1 if the
  // last `window` samples are all silence. Run once when Chop starts, not per sample.
  int LoudestHit(int window) const {
    const int n = window < filled_ ? window : filled_;
    auto at = [this](int a) {                 // |sample| a samples back, the louder side
      int i = rep_w_ - 1 - a;
      if (i < 0) i += rep_frames_;
      const int x = rep_[2 * i] < 0 ? -rep_[2 * i] : rep_[2 * i], y = rep_[2 * i + 1] < 0 ? -rep_[2 * i + 1] : rep_[2 * i + 1];
      return x > y ? x : y;
    };
    int best = -1, top = 0;
    for (int a = 0; a < n; ++a) { const int v = at(a); if (v > top) { top = v; best = a; } }
    if (top < (int)(kSound * 32767.f)) return -1;
    int start = best;
    const int back = (int)(0.030f * sr_);
    for (int a = best + 1; a < n && a <= best + back; ++a) if (at(a) * 10 >= top) start = a;
    return start;
  }
  // STUTTER: a loop "anchored" on a drum hit counts forward from loop_start_
  bool anchored_ = false;
  int lock_ = -1;             // samples recorded since the held hit, -1 = none held
  int loop_start_ = 0;

  // The reverb for one block: on while sent to or still ringing (Mix is its send, so a tail rings out
  // when it comes down); once silent its memory is wiped a little each block, so it starts clean.
  // gate_len: how long a hit opens the gate, in samples (0 = no gate).
  FX_SLOW bool ReverbBlock(const Params &p, const Live &live, int n, int &gate_len) {
    rmix_t_ = plate_.ready() ? p.rv_mix * 0.01f : 0.f;
    const bool on = plate_.ready() && (rmix_t_ > 0.f || rmix_ > 0.f || rv_quiet_ < (int)(0.3f * sr_));
    if (!on) {
      rv_running_ = false;
      plate_.Wipe(n * 16);
      rsize_ = -1.f;
      return false;
    }
    if (!rv_running_ && !plate_.wiped()) plate_.Wipe(1 << 30);   // back on before the wipe was done
    rv_running_ = true;
    plate_.Dirty();
    const float size_to = 0.5f + p.rv_size * 0.005f;
    const float slow = 1.f - expf(-(float)n / (0.5f * sr_));      // Size glides over about half a second
    rsize_ = rsize_ < 0.f ? size_to : rsize_ + (size_to - rsize_) * slow;
    const int pre = p.rv_pre ? FitSamples(live.beat_s * kPreBeats[p.rv_pre], sr_, plate_.pre_max()) : 0;
    plate_.Set(rsize_, 0.25f + p.rv_decay * 0.0072f, 0.05f + (100 - p.rv_tone) * 0.0075f, 0.25f + p.rv_tone * 0.007495f, pre);
    gate_len = p.rv_gate ? (int)(live.beat_s * kGateBeats[p.rv_gate] * sr_) : 0;
    plate_.Check();
    if (!isfinite(rlow1_) || !isfinite(rlow2_)) rlow1_ = rlow2_ = 0.f;
    return true;
  }
  // One sample: the send (lows cut, so the kick stays dry) into the plate, out as rv[]; returns the
  // gate's gain. GATED: each drum hit opens the gate for gate_len samples, then it shuts fast.
  FX_SLOW float ReverbSample(float in, float peak, int gate_len, float env_fall, int hit_gap, float *rv) {
    Glide(rmix_, rmix_t_);
    in *= rmix_;
    rlow1_ += (in - rlow1_) * low_c_;
    in -= rlow1_;
    rlow2_ += (in - rlow2_) * low_c_;
    in -= rlow2_;
    plate_.Process(in, rv[0], rv[1]);
    if (since_gate_ < kNoHit) ++since_gate_;
    if (gate_len) {
      if (peak > rv_env_ * 2.f + 0.1f && since_gate_ > hit_gap) { gate_left_ = gate_len; since_gate_ = 0; }
      if (gate_left_ > 0) { --gate_left_; gate_g_ += gate_open_; } else gate_g_ -= gate_close_;
    } else gate_g_ += gate_close_;
    gate_g_ = gate_g_ > 1.f ? 1.f : (gate_g_ < 0.f ? 0.f : gate_g_);
    rv_env_ = peak > rv_env_ ? peak : rv_env_ * env_fall;
    if (fabsf(rv[0]) + fabsf(rv[1]) > 0.0002f) rv_quiet_ = 0; else if (rv_quiet_ < kNoHit) ++rv_quiet_;
    return gate_g_;
  }

  Plate plate_;
  float rmix_ = 0.f, rmix_t_ = 0.f, rsize_ = -1.f, rv_env_ = 0.f, gate_g_ = 1.f, rlow1_ = 0.f, rlow2_ = 0.f;
  float gate_open_ = 0.02f, gate_close_ = 0.004f;   // the gate opens in 1 ms, shuts in 6 ms
  int gate_left_ = 0, since_gate_ = kNoHit, rv_quiet_ = kNoHit;
  bool rv_running_ = false;

  int16_t *echo_ = nullptr, *rep_ = nullptr;
  int echo_len_ = 0, rep_frames_ = 0, echo_w_ = 0, rep_w_ = 0;
  float send_ = 0.f, elevel_ = 0.f, fb_ = 0.f, knee_ = 0.f, delay_ = 0.f, hp_ = 0.f, lp_ = 0.f;
  int filled_ = 0, loop_end_ = 0, loop_len_ = 0, loop_max_ = 0, loop_pos_ = 0;
  float rep_mix_ = 0.f;
  bool loop_rev_ = false;
  volatile bool looping_ = false;
  // Chop: loops since the start, where the next one starts (in 1/32 notes), the JUMP dice
  int chop_n_ = 0, chop_at_ = 0;
  uint32_t chop_rng_ = 1;
  uint32_t NextChop() { chop_rng_ ^= chop_rng_ << 13; chop_rng_ ^= chop_rng_ >> 17; chop_rng_ ^= chop_rng_ << 5; return chop_rng_ >> 8; }
};

} // namespace fx
