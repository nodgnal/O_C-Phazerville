// Copyright (c) 2026 nodgnal
//
// Jan's Freakout, named for Jan.
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

// Jan's Freakout - engine.
//
// Pure C++, no Arduino / O_C dependencies, so it can be tested on a PC.
// The app wrapper (JansFreakout.h) calls Engine::Tick() once per ISR tick
// (every 60 us) and copies Engine::out[] to the 8 DAC outputs.
//
// HOW IT WORKS (the one idea to understand)
//   One master clock counts beats:  beat (whole beats) + frac (0..2^32 = 1 beat).
//   Every lane has a ratio num/den. Its phase is the fractional part of
//       (beat + frac) * num / den
//   so all lanes are computed from the same master position and can never
//   drift apart. A lane "cycle" is one trip of that phase from 0 to 1.
//   Each cycle either fires or is skipped (Euclid mask, then probability).
//   Inside a cycle the shape (gate, LFO, envelope, random) is a function of phase.
//
// Beat counter wraps at kSuperBeats, a number every ratio denominator divides,
// so lane phases stay continuous across the wrap.

#ifndef JF_ENGINE_H_
#define JF_ENGINE_H_

#include <stdint.h>
#include <stddef.h>
#include <math.h>

#ifndef FLASHMEM
#define FLASHMEM            // on the PC; on the Teensy it places code in flash, not RAM1
#endif
// Name and kit tables the screen and the settings code read (never the tick): in flash on the
// Teensy (v8.3), where const data would otherwise sit in RAM1. Flash is read directly there. Each
// gets its own .progmem.* section (the linker collects them all), so a table inside an inline
// function and one outside it never share a section.
#if defined(__IMXRT1062__)
#define JF_FLASH(name) __attribute__((section(".progmem.jf_" #name)))
#else
#define JF_FLASH(name)
#endif

namespace jf {

static constexpr int kLanes = 8;
static constexpr uint32_t kTickMicros = 60;   // OC_CORE_TIMER_RATE
// 2^14 * 3^3 * 5 * 7. Every denominator in kRatios divides this.
static constexpr uint32_t kSuperBeats = 16384u * 945u;

// ---------------------------------------------------------------- shapes
enum Shape : uint8_t {
  SHAPE_GATE, SHAPE_RATCHET2, SHAPE_RATCHET4,
  SHAPE_TRIANGLE, SHAPE_TRAPEZOID, SHAPE_SINE, SHAPE_HUMP,
  SHAPE_EXP_ENV, SHAPE_LOG_ENV, SHAPE_RANDOM, SHAPE_SMOOTH_RANDOM,
  SHAPE_PITCH,                  // CV lanes only: a seeded melody quantized to the lane's scale
  // v7.0, added after PITCH so saved shape numbers keep their meaning (the screen lists them
  // in kShapeOrder instead):
  SHAPE_RAMP_UP, SHAPE_RAMP_DOWN,   // -1 to +1 and +1 to -1 over the cycle
  SHAPE_SQUARE,                     // +1 for WD % of the cycle, then -1
  SHAPE_COUNT
};

static const char *const kShapeNames[SHAPE_COUNT] JF_FLASH(kShapeNames) = {
  "GATE", "RATCH2", "RATCH4", "TRI", "TRAPEZ", "SINE", "HUMP",
  "EXPENV", "LOGENV", "RANDOM", "SMOOTH", "PITCH", "RAMPUP", "RAMPDN", "SQUARE"
};
// The order SH steps through on screen: gates, then the LFO shapes, envelopes, random, pitch.
static const uint8_t kShapeOrder[SHAPE_COUNT] = {
  SHAPE_GATE, SHAPE_RATCHET2, SHAPE_RATCHET4, SHAPE_SQUARE, SHAPE_TRIANGLE, SHAPE_RAMP_UP,
  SHAPE_RAMP_DOWN, SHAPE_TRAPEZOID, SHAPE_SINE, SHAPE_HUMP, SHAPE_EXP_ENV, SHAPE_LOG_ENV,
  SHAPE_RANDOM, SHAPE_SMOOTH_RANDOM, SHAPE_PITCH
};
static inline int ShapeOrderIndex(int shape) {
  for (int i = 0; i < SHAPE_COUNT; ++i) if (kShapeOrder[i] == shape) return i;
  return 0;
}

// What a lane is for. The type decides which settings the UI shows and how the
// output is built.
//   TRIG  drum trigger: short fixed-length pulse (width = milliseconds)
//   GATE  note gate for a VCO/VCA: width in %, accents, 303 ties
//   CV    LFOs, envelopes, random, or a PITCH melody through a scale
enum LaneType : uint8_t { TYPE_TRIG, TYPE_GATE, TYPE_CV, TYPE_COUNT };
static const char *const kTypeNames[TYPE_COUNT] JF_FLASH(kTypeNames) = { "TRIG", "GATE", "CV" };

// Where a lane's step pattern comes from.
enum PatSrc : uint8_t { SRC_EUCLID, SRC_3PO, SRC_COUNT };
static const char *const kSrcNames[SRC_COUNT] JF_FLASH(kSrcNames) = { "EUCLID", "3PO" };

// Scale hook. The wrapper points this at the firmware quantizer so lanes use the
// real Phazerville scales. note 64 = 0 V, one step = one scale degree. Returns raw
// pitch units (128 per semitone). The default is chromatic.
typedef int32_t (*PitchFn)(int lane, int note);
inline int32_t ChromaticPitch(int, int note) { return (int32_t)(note - 64) * 128; }

// ---------------------------------------------------------------- CV modulation
// Each of the 8 CV inputs is a slot: it can steer ONE setting of one lane (or of all
// lanes). The input is attenuated/inverted and offset, then moves the setting across
// its range:
//     u     = clamp( cv/5V * atten + offset , -1, 1 )      (atten and offset in units of 5 %)
//     value = clamp( knob + u * (max - min) , min, max )
// So +5 V at 100 % sweeps the whole range up from the knob, -5 V sweeps it down, and
// the offset moves the middle without any cable. Two slots on one setting add up.
enum ModParam : uint8_t {
  JM_DENSITY, JM_RANGE, JM_PROB, JM_LEVEL, JM_OFFSET, JM_WIDTH,
  JM_SLEW, JM_ACCENT, JM_TIE, JM_PULSES, JM_SEED, JM_BANK,
  JM_OCTJ, JM_REPEAT, JM_BIAS, JM_SKEW, JM_ATTACK, JM_DECAY,
  JM_DRIFT,                                    // v8.3 (saves before format 10 had the macros one lower)
  JM_ENERGY, JM_CHAOS, JM_SPACE, JM_FOCUS,     // v8.1: the four macros (see "macros" below)
  JM_COUNT
};
static constexpr int JM_MACRO0 = JM_ENERGY;   // the first macro; macro m is JM_MACRO0 + m
struct ModInfo { const char *name; int16_t lo, hi; };
static_assert(JM_COUNT <= 32, "Engine::modded is a 32-bit mask: one bit per CV-steerable setting");
static const ModInfo kModInfo[JM_COUNT] = {
  {"DN", 0, 7}, {"RG", 0, 24}, {"PB", 0, 100}, {"LV", -100, 100}, {"OF", -100, 100},
  {"WD", 1, 100}, {"SL", 0, 100}, {"AC", 0, 100}, {"TI", 0, 100},
  {"PL", 0, 32},      // pulses: the top is the lane's step count
  {"SD", 0, 255},     // seed: moves by up to +-255 and wraps, so CV picks a different pattern
  {"BK", 0, 3},       // seed bank A-D: a CV or gate picks the bank (switches on the next bar's 1)
  {"OJ", 0, 100}, {"RP", 0, 100}, {"BI", 0, 100},
  {"SK", -100, 100},  // skew of a CV shape
  {"AK", 1, 100}, {"DK", 1, 100},  // attack and decay of a CV shape, % of the cycle
  {"DR", 0, 100},     // drift of a 3PO pattern (v8.3)
  // v8.1 macros: CV pushes the played settings toward the macro's aims, 0..100 % (+5 V at A100 = 100 %).
  // Below 0 V does nothing: a macro amount has no negative side.
  {"EN", 0, 100}, {"CH", 0, 100}, {"SP", 0, 100}, {"FO", 0, 100}
};

// ---------------------------------------------------------------- macros
// A macro moves up to three settings at once, each toward its own aim:
//     setting = base + (aim - base) * amount / 100
// An aim the base is already past leaves that setting alone (Tie 70 stays 70 under Energy).
//   Energy  Density (3PO) toward 7, Probability toward 100, Tie (TRIG, GATE, pitch) toward 50
//   Chaos   Drift (own 3PO pattern) toward 100, Octave jump toward 60, Repeat toward 40 (pitch)
//   Space   Probability toward 0, Loop shorter toward 4 steps; a lane with Loop OFF first gets a
//           loop the length of its pattern (and stays OFF at 0)
//   Focus   pitch lanes: Range toward 0 (root only), Bias toward 100, Octave jump toward 0
// The PLAY page turns a macro by writing the lane's settings (Engine::lane, saved); CV pushes the
// played copy (Engine::eff) the same way from whatever the knobs and the other CV inputs give, so
// the knob values are never touched. Both use the rules below.
enum MacroId : uint8_t { MC_ENERGY, MC_CHAOS, MC_SPACE, MC_FOCUS, MC_COUNT };
static_assert(JM_MACRO0 + MC_COUNT == JM_COUNT, "the macros are the last CV settings, in MacroId order");
// target: 0 = off, 1..8 = that lane, 9 = all lanes, 10 = the FX sets (v8.3, FX build; param 0..2 =
// Morph FX, Glitch FX, Chop FX, see Engine::fx_u)
static constexpr int kModTargetAll = kLanes + 1;
static constexpr int kModTargetFx = kLanes + 2;
static constexpr int kFxSets = 3;
struct ModSlot {
  uint8_t target = 0;
  uint8_t param = JM_DENSITY;
  int8_t atten = 20;             // -40..40, units of 5 %  (20 = 100 %, negative inverts)
  int8_t offset = 0;             // -20..20, units of 5 %  of full scale (+-5 V)
  // v8.2 lane patching: where the input reads from. 0 = its own jack (the default), 1..8 = jack
  // IN1..IN8, 9..16 = lane L1..L8's output (as if patched by cable, read one tick late).
  uint8_t src = 0;
};
static constexpr int kModSources = 2 * kLanes;   // the SR list: IN1..IN8, then L1..L8
// SR list position (0..15) of slot s's source, and back. The slot's own jack is stored as 0, so a
// plain ModSlot() always reads its own jack.
inline int SourceIndex(const ModSlot &m, int s) { return m.src == 0 || m.src > kModSources ? s : m.src - 1; }
inline uint8_t SourceCode(int k, int s) { return k == s ? 0 : (uint8_t)(k + 1); }

// ---------------------------------------------------------------- ratios
struct Ratio { uint16_t num, den; };

// Cycles per beat = num / den.  x4 = sixteenth notes, /4 = one cycle per bar.
static const Ratio kRatios[] = {
  {1,16384},{1,8192},{1,4096},{1,2048},{1,1024},{1,512},{1,256},{1,128},
  {1,96},{1,64},{1,48},{1,32},{1,24},{1,16},{1,12},{1,10},{1,9},{1,8},
  {1,7},{1,6},{1,5},{1,4},{1,3},{2,5},{1,2},{2,3},{3,4},{4,5},
  {1,1},
  {5,4},{4,3},{3,2},{5,3},{7,4},{2,1},{5,2},{3,1},{4,1},{5,1},{6,1},{7,1},
  {8,1},{9,1},{10,1},{12,1},{16,1},{24,1},{32,1},{48,1},{64,1},{96,1},
  {128,1},{192,1}
};
static constexpr int kNumRatios = sizeof(kRatios) / sizeof(kRatios[0]);

inline int FindRatio(int num, int den) {
  for (int i = 0; i < kNumRatios; ++i)
    if (kRatios[i].num == num && kRatios[i].den == den) return i;
  return 0;
}

// ---------------------------------------------------------------- euclid presets
// Pattern for step s:  hit if ((((s + rot) % steps) * pulses) % steps) < pulses
struct EuclidPreset { const char *name; uint8_t steps, pulses, rot; };

static const EuclidPreset kEuclid[] JF_FLASH(kEuclid) = {
  {"OFF",     0,  0, 0},
  {"4FLOOR",  16, 4, 0},
  {"OFFBEAT", 16, 4, 2},
  {"BKBEAT",  16, 2, 4},
  {"8THS",    16, 8, 0},
  {"16THS",   16, 16, 0},
  {"TRESILL", 8,  3, 0},
  {"CINQUIL", 8,  5, 2},
  {"BOSSA",   16, 5, 10},
  {"SAMBA",   16, 7, 0},
  {"9/16",    16, 9, 6},
  {"BELL",    12, 7, 4},
  {"VENDA",   12, 5, 0},
  {"AKSAK",   9,  4, 3},
  {"CUMBIA",  4,  3, 0},
  {"KHAFIF",  5,  2, 3},
  {"3/7",     7,  3, 3},
  {"11/24",   24, 11, 0},
  {"CUSTOM",  0,  0, 0},   // keeps whatever steps/pulses/rot the lane has
};
static constexpr int kNumEuclid = sizeof(kEuclid) / sizeof(kEuclid[0]);
static constexpr int kEuclidOff = 0;
static constexpr int kEuclidCustom = kNumEuclid - 1;

inline bool EuclidHit(uint32_t idx, int steps, int pulses, int rot) {
  if (steps <= 0) return true;                 // euclid disabled
  uint32_t s = (idx % (uint32_t)steps + (uint32_t)rot) % (uint32_t)steps;
  return ((s * (uint32_t)pulses) % (uint32_t)steps) < (uint32_t)pulses;
}

// ---------------------------------------------------------------- helpers
inline uint32_t Mix(uint32_t x) {            // lowbias32 integer hash
  x ^= x >> 16; x *= 0x7feb352dU;
  x ^= x >> 15; x *= 0x846ca68bU;
  x ^= x >> 16;
  return x;
}

// Deterministic "random": same seed + lane + index always gives the same value,
// which is what makes looped random patterns repeatable and saveable.
inline uint32_t Rand32(uint16_t seed, int lane, uint32_t idx, uint32_t salt) {
  return Mix(Mix(((uint32_t)seed << 8 | (uint32_t)lane) ^ (salt * 0x9E3779B1U)) + idx * 0x85EBCA6BU);
}

// Signed Q15 random, -32767..32767
inline int32_t RandQ15(uint16_t seed, int lane, uint32_t idx) {
  int32_t v = (int32_t)(Rand32(seed, lane, idx, 2) >> 16) - 32768;
  return v < -32767 ? -32767 : v;
}

// Phase (0..2^32) of ratio num/den at master position beat + frac/2^32.
// Exact integer math: no drift. beat must be < kSuperBeats, den must divide it.
inline uint32_t LanePhase(uint32_t beat, uint32_t frac, uint32_t num, uint32_t den) {
  uint64_t s = (((uint64_t)beat * num) << 32) + (uint64_t)frac * num;
  if (den == 1) return (uint32_t)s;
  return (uint32_t)((s % ((uint64_t)den << 32)) / den);
}

// ---------------------------------------------------------------- lane
struct LaneSettings {            // saved
  uint8_t shape = SHAPE_GATE;
  uint8_t ratio = 0;             // index into kRatios
  uint8_t width = 50;            // 1..100 %
  int8_t  level = 50;            // -100..100 %  of 10 V
  int8_t  offset = 0;            // -100..100 %  of 10 V
  uint8_t phase = 0;             // 0..99 %  phase offset
  uint8_t prob = 100;            // 0..100 %
  uint8_t steps = 0;             // euclid steps, 0 = off
  uint8_t pulses = 0;
  uint8_t rot = 0;
  uint8_t preset = kEuclidOff;   // index into kEuclid
  uint8_t loop = 0;              // 0 = never repeats, else repeat every N cycles
  uint16_t seed = 1;
  uint8_t mute = 0;
  // --- v2: lane types, 3PO-style patterns, pitch
  uint8_t type = TYPE_CV;        // LaneType
  uint8_t src = SRC_EUCLID;      // PatSrc
  uint8_t density = 0;           // 3PO density 0..7 (0 = sparsest, 7 = every step). Before v7.6: 0..14, 7 sparsest
  uint8_t accent = 0;            // 0..100, 50 = TB-3PO's accent rate
  uint8_t tie = 0;               // 0..100, 50 = TB-3PO's slide rate
  uint8_t range = 7;             // PITCH: highest scale degree above the root, 0..24
  int8_t  trans = 0;             // PITCH: transpose in scale degrees, -24..24
  int8_t  oct = 0;               // PITCH: octave shift, -3..3
  uint8_t slew = 40;             // PITCH: slide time, 0..100 (about 60 ms at 40)
  uint8_t follow = 0;            // 0 = own pattern, n = use lane n's pattern and timing
  uint8_t scale = 0;             // PITCH: firmware scale index (set by the wrapper)
  uint8_t root = 0;              // PITCH: root note 0..11
  // --- v3: playable 3PO
  uint8_t drift = 0;             // 0..100 %: chance each step is re-rolled once per pass of the pattern
  uint8_t lock = 0;              // 1 = freeze the pattern as it is now (seed, density, drift ignored)
  // --- v5: seed bank. Four seeds per lane, A-D. `seed` is the seed of the selected bank
  // (what SD edits); seeds[] holds the other three. Use Engine::SelectBank to switch.
  uint16_t seeds[4] = {1, 2, 3, 4};
  uint8_t bank = 0;              // selected bank 0..3
  // --- v6: pitch extras (PITCH lanes)
  uint8_t octj = 0;              // 0..100 %: chance a note jumps an octave up or down (TB-3PO style)
  uint8_t repeat = 0;            // 0..100 %: chance a note repeats the note before it
  uint8_t bias = 0;              // 0..100 %: chance a note is pulled to the root or the fifth
  // --- v7: performance mute group
  uint8_t xdrop = 0;             // 1 = this lane drops out when X is pressed
  int8_t  skew = 0;              // CV shapes: -100..100, bends the cycle (0 = as drawn)
  // --- v8: attack and decay of CV shapes, % of the cycle (50 / 50 = the whole cycle, as drawn)
  uint8_t att = 50;              // 1..100: the rising half of the shape takes this much of the cycle
  uint8_t dec = 50;              // 1..100: the falling half takes this much; the rest of the cycle rests
  // --- v8.3: feel (TRIG, GATE and PITCH lanes with their own timing; a follower takes its leader's)
  int8_t  nudge = 0;             // -30..30 ms: every step this much late (+) or early (-)
  uint8_t human = 0;             // 0..30 ms: each step starts up to this much late, at random
  // --- v8.3: CV shapes
  uint8_t restart = 0;           // 0..100 %: chance on each beat that the cycle starts again
  uint8_t riser = 0;             // 0 off, 1 / 2 / 3 = 1 / 2 / 4 bars: while the X lanes are out, the
                                 // lane's level ramps from 0 up to itself over that time
};
static constexpr int kNudgeMax = 30, kHumanMax = 30;
inline int RiserBars(int r) { return r <= 0 ? 0 : 1 << (r > 3 ? 2 : r - 1); }

struct LaneState {               // runtime only
  uint32_t last_phase = 0;
  uint32_t cycle = 0;
  bool active = true;            // this step sounds
  bool accent = false;           // this step is accented
  bool held = false;             // gate is held into the next step (303 tie)
  bool prev_held = false;        // the same, for the step before this one
  bool slide_in = false;         // the previous step held, so glide into this pitch
  bool resync = true;
  int32_t rnd_cur = 0, rnd_prev = 0;
  uint32_t phase = 0;            // for display
  uint32_t since = 0;            // ticks since this step began (for TRIG length)
  int32_t pitch_target = 0;      // raw pitch of the current note
  int64_t pitch_cur = 0;         // glided pitch, raw << 8
  uint8_t step_pos = 0;          // position in the pattern, for the display
  uint16_t wait = 0;             // Humanize: ticks until the step that is due begins (0 = none due)
  uint32_t ph0 = 0;              // Restart: subtracted from the phase (where the cycle last started again)
};

static constexpr int kBpm10Min = 100;    // 10.0 BPM
static constexpr int kBpm10Max = 3300;   // 330.0 BPM

class Engine {
 public:
  LaneSettings lane[kLanes];
  LaneState st[kLanes];
  int32_t out[kLanes] = {0};     // raw output, 1536 per volt

  // transport
  int bpm10 = 1200;
  bool running = true;
  bool ext_sync = false;
  uint8_t resets = 0;            // counts ResetPosition calls (wraps): MIDI out sends Start on a change
  uint8_t ext_ppqn = 1;          // clock pulses per beat (1, 2, 4, 8, 24 ...)

  // scaling, set by the wrapper from the real DAC range
  int32_t raw_per_volt = 1536;
  int32_t out_min = -15360, out_max = 15360;

  uint32_t beat = 0, frac = 0;

  // Swing (v8.3), 50..75 %: where the second 16th of each 8th note starts, in % of the 8th. 50 is
  // straight, 66 a triplet feel, 75 dotted. It bends the time of every lane stepping in 16ths or
  // faster (x4, x8, x16 ...; a follower with its leader); slower lanes have no off-beat 16ths.
  uint8_t swing = 50;

  // X drop: a mute group for builds. X takes every lane with xdrop out at once; a second X
  // brings them back on the next bar's 1 (every 4 beats, counted from step 1). Lanes keep
  // counting while out, so they come back in time. Not saved: the app starts with all in.
  uint8_t x_drop = 0;            // 1 = the X lanes are out
  uint8_t x_ret = 0;             // 1 = they come back on the next bar's 1
  void XPress() {
    if (!x_drop) { x_mark_ = 1; x_drop = 1; x_ret = 0; }   // the tick notes where (the riser counts from there)
    else if (!running) { x_drop = 0; x_ret = 0; }       // stopped: no bar to wait for
    else x_ret ^= 1;                                     // a second press while waiting cancels it
  }
  bool XOut(int l) const { return x_drop && lane[l].xdrop; }
  // The master position as one number: whole beats in the top 32 bits.
  uint64_t Pos() const { return (uint64_t)beat << 32 | frac; }

  PitchFn pitch_fn = ChromaticPitch;

  // CV modulation. lane[] holds the knob settings (what the UI edits and what is saved);
  // eff[] is what the engine actually plays: lane[] plus the CV inputs' contribution.
  LaneSettings eff[kLanes];
  ModSlot mod[kLanes];           // one per CV input
  int32_t cv_in[kLanes] = {0};   // raw CV, 1536 per volt, set by the wrapper every tick
  uint32_t modded[kLanes] = {0}; // bit p set = setting p of this lane is moved by CV (for the display)
  uint8_t cv_macro[kLanes][MC_COUNT] = {};   // v8.1: each macro's CV amount on each lane, 0..100 (display)
  // v8.3: CV on the FX sets (target kModTargetFx). fx_u[k] is how far set k is pushed, -1..1 of its
  // whole range (the app adds u * 200 to the set's position), fx_on bit k = an input steers set k.
  float fx_u[kFxSets] = {0.f, 0.f, 0.f};
  uint8_t fx_on = 0;

  // What input s reads now, raw (1536 per volt): a jack, or a lane's output from the last tick.
  // A muted or X-dropped lane reads 0 V, so muting a lane silences its routing too.
  int32_t SourceRaw(int s) const {
    const int k = SourceIndex(mod[s], s);
    if (k < kLanes) return cv_in[k];
    const int l = k - kLanes;
    return (lane[l].mute || XOut(l)) ? 0 : out[l];
  }

  // For the display: the knob value and the live (modulated) value of one setting.
  // A macro has no knob value in the engine (the PLAY page writes the settings themselves), so for a
  // macro the knob reads 0 and the live value is its CV amount.
  int KnobValue(int l, int p) const { return p >= JM_MACRO0 ? 0 : GetMod(lane[l], p); }
  int LiveValue(int l, int p) const { return p >= JM_MACRO0 ? (p < JM_COUNT ? cv_macro[l][p - JM_MACRO0] : 0) : GetMod(eff[l], p); }

  // ---- macro rules (see "macros" at the top) ----
  static int MacroLerp(int base, int aim, int amt, bool up) {
    if (up ? aim <= base : aim >= base) return base;
    return base + (aim - base) * amt / 100;
  }
  // The three settings macro m moves, read from L.
  static void MacroGet(int m, const LaneSettings &L, uint8_t *v) {
    if (m == MC_ENERGY)     { v[0] = L.density; v[1] = L.prob; v[2] = L.tie; }
    else if (m == MC_CHAOS) { v[0] = L.drift; v[1] = L.octj; v[2] = L.repeat; }
    else if (m == MC_SPACE) { v[0] = L.prob; v[1] = L.loop; v[2] = 0; }
    else                    { v[0] = L.range; v[1] = L.bias; v[2] = L.octj; }
  }
  // What they should be at amount amt (0..100) from base b, for lane t whose settings are L.
  void MacroCalc(int m, int t, const LaneSettings &L, const uint8_t *b, int amt, uint8_t *v) const {
    const bool pitch = L.type == TYPE_CV && L.shape == SHAPE_PITCH;
    v[0] = b[0]; v[1] = b[1]; v[2] = b[2];
    if (amt <= 0) return;
    if (amt > 100) amt = 100;
    if (m == MC_ENERGY) {
      if (L.src == SRC_3PO) v[0] = (uint8_t)MacroLerp(b[0], 7, amt, true);
      v[1] = (uint8_t)MacroLerp(b[1], 100, amt, true);
      if (L.type != TYPE_CV || pitch) v[2] = (uint8_t)MacroLerp(b[2], 50, amt, true);
    } else if (m == MC_CHAOS) {
      if (LeaderOf(t) == t && L.src == SRC_3PO) v[0] = (uint8_t)MacroLerp(b[0], 100, amt, true);
      if (pitch) { v[1] = (uint8_t)MacroLerp(b[1], 60, amt, true); v[2] = (uint8_t)MacroLerp(b[2], 40, amt, true); }
    } else if (m == MC_SPACE) {
      v[0] = (uint8_t)MacroLerp(b[0], 0, amt, false);
      const int len = b[1] ? b[1] : (L.steps ? L.steps : 16);   // Loop OFF: start from the pattern length
      v[1] = (uint8_t)MacroLerp(len, 4, amt, false);
    } else if (pitch) {                                          // Focus
      v[0] = (uint8_t)MacroLerp(b[0], 0, amt, false);
      v[1] = (uint8_t)MacroLerp(b[1], 100, amt, true);
      v[2] = (uint8_t)MacroLerp(b[2], 0, amt, false);
    }
  }
  static void MacroPut(int m, LaneSettings &L, const uint8_t *v) {
    if (m == MC_ENERGY)     { L.density = v[0]; L.prob = v[1]; L.tie = v[2]; }
    else if (m == MC_CHAOS) { L.drift = v[0]; L.octj = v[1]; L.repeat = v[2]; }
    else if (m == MC_SPACE) { L.prob = v[0]; L.loop = v[1]; }
    else                    { L.range = v[0]; L.bias = v[1]; L.octj = v[2]; }
  }

  // Fold the CV inputs into eff[]. Runs every 8 ticks (about 0.5 ms).
  void ApplyMods() {
    for (int i = 0; i < kLanes; ++i) eff[i] = lane[i];
    float acc[kLanes][JM_COUNT];
    for (int i = 0; i < kLanes; ++i) {
      modded[i] = 0;
      for (int p = 0; p < JM_COUNT; ++p) acc[i][p] = 0.0f;
      for (int m = 0; m < MC_COUNT; ++m) cv_macro[i][m] = 0;
    }
    float fu[kFxSets] = {0.f, 0.f, 0.f};
    uint8_t fon = 0;
    for (int s = 0; s < kLanes; ++s) {
      const ModSlot &m = mod[s];
      const bool fx = m.target == kModTargetFx && m.param < kFxSets;
      if (!fx && (m.target == 0 || m.target > kModTargetAll || m.param >= JM_COUNT)) continue;
      cv_f_[s] += ((float)SourceRaw(s) - cv_f_[s]) * 0.25f;    // smooth ADC noise
      float u = cv_f_[s] / (5.0f * (float)raw_per_volt) * (float)m.atten * 0.05f + (float)m.offset * 0.05f;
      if (u > 1.0f) u = 1.0f;
      if (u < -1.0f) u = -1.0f;
      if (fx) { fu[m.param] += u; fon |= (uint8_t)(1u << m.param); continue; }
      const int t0 = m.target == kModTargetAll ? 0 : m.target - 1;
      const int t1 = m.target == kModTargetAll ? kLanes - 1 : m.target - 1;
      for (int t = t0; t <= t1; ++t) {
        const int hi = m.param == JM_PULSES ? (int)lane[t].steps : (int)kModInfo[m.param].hi;
        acc[t][m.param] += u * (float)(hi - kModInfo[m.param].lo);
        modded[t] |= (uint32_t)(1u << m.param);
      }
    }
    for (int k = 0; k < kFxSets; ++k) fx_u[k] = fu[k];
    fx_on = fon;
    for (int t = 0; t < kLanes; ++t) {
      for (int p = 0; p < JM_COUNT; ++p) {
        if (!(modded[t] & (1u << p))) { has_last_[t][p] = false; continue; }
        const int lo = kModInfo[p].lo;
        const int hi = p == JM_PULSES ? (int)lane[t].steps : (int)kModInfo[p].hi;
        float tf = (float)GetMod(lane[t], p) + acc[t][p];
        if (p != JM_SEED) { if (tf < (float)lo) tf = (float)lo; if (tf > (float)hi) tf = (float)hi; }
        // hysteresis: the integer only changes once the value is clearly past the halfway
        // point, so a noisy input sitting on a boundary cannot flicker a pattern
        int &last = last_[t][p];
        if (!has_last_[t][p] || fabsf(tf - (float)last) > 0.65f) { last = (int)lroundf(tf); has_last_[t][p] = true; }
        int v = last;
        if (p != JM_SEED) { if (v < lo) v = lo; if (v > hi) v = hi; }
        if (p >= JM_MACRO0) cv_macro[t][p - JM_MACRO0] = (uint8_t)v;   // a macro: applied below
        else SetMod(eff[t], p, v);
      }
    }
    // v8.1: CV on a macro pushes the played settings, from what the knobs and the CV above give,
    // in the order Energy, Chaos, Space, Focus.
    for (int t = 0; t < kLanes; ++t)
      for (int m = 0; m < MC_COUNT; ++m) {
        if (!cv_macro[t][m]) continue;
        uint8_t b[3], v[3];
        MacroGet(m, eff[t], b);
        MacroCalc(m, t, eff[t], b, cv_macro[t][m], v);
        MacroPut(m, eff[t], v);
      }
    // The bank a lane plays switches only on the bar's 1 (see ApplyBar), so the base seed
    // comes from the playing bank, then any SD modulation moves it.
    for (int t = 0; t < kLanes; ++t) {
      const int sd = (int)eff[t].seed - (int)lane[t].seed;          // CV amount on SD (0 if none)
      eff[t].seed = (uint16_t)(BankSeed(t, play_bank_[t]) + sd);
    }
  }

  // Seed of bank b of lane l. The selected bank's seed lives in lane.seed (SD edits it).
  uint16_t BankSeed(int l, int b) const {
    const LaneSettings &ls = lane[l];
    b &= 3;
    return b == ls.bank ? ls.seed : ls.seeds[b];
  }
  // Switch the selected bank: keep the current seed in its slot, bring the new one to SD.
  FLASHMEM void SelectBank(int l, int b) {
    LaneSettings &ls = lane[l];
    b = b < 0 ? 0 : (b > 3 ? 3 : b);
    ls.seeds[ls.bank & 3] = ls.seed;
    ls.bank = (uint8_t)b;
    ls.seed = ls.seeds[b];
    pend_[l] = 0;                                // a waiting roll was for the old bank
  }
  // Store the current seed into another bank (to keep a find before exploring further).
  void CopySeedTo(int l, int b) { if (b >= 0 && b < 4) { if (b == lane[l].bank) return; lane[l].seeds[b] = lane[l].seed; } }
  int PlayingBank(int l) const { return play_bank_[LeaderOf(l)]; }

  // Change a lane's type and give it sensible defaults for that type.
  FLASHMEM void SetType(int l, int t) {
    LaneSettings &ls = lane[l];
    t = t < 0 ? 0 : (t >= TYPE_COUNT ? TYPE_COUNT - 1 : t);
    if (t == ls.type) return;
    ls.type = (uint8_t)t;
    ls.offset = 0;
    if (t == TYPE_TRIG) { ls.shape = SHAPE_GATE; ls.width = 10; ls.level = 50; }
    else if (t == TYPE_GATE) { ls.shape = SHAPE_GATE; ls.width = 50; ls.level = 30; }
    else { ls.shape = SHAPE_SINE; ls.width = 50; ls.level = 50; }
    ls.skew = 0; ls.att = 50; ls.dec = 50;      // CV shape settings back to "as drawn"
    st[l].resync = true;
  }

  // Nudge and Humanize work on step lanes (TRIG, GATE, PITCH), not on CV shapes.
  static bool Feel(const LaneSettings &tl) { return !(tl.type == TYPE_CV && tl.shape != SHAPE_PITCH); }
  // Which lane supplies lane i's pattern and timing (itself unless it follows a
  // lane that has its own pattern).
  int LeaderOf(int i) const {
    const int f = lane[i].follow;
    if (f >= 1 && f <= kLanes && f - 1 != i && lane[f - 1].follow == 0) return f - 1;
    return i;
  }

  FLASHMEM void Init() {
    for (int i = 0; i < kLanes; ++i) {
      lane[i] = LaneSettings(); mod[i] = ModSlot();
      for (int b = 0; b < 4; ++b) lane[i].seeds[b] = (uint16_t)(1 + i * 7919 + b * 1009);
      lane[i].seed = lane[i].seeds[0];
    }
    LoadKit(0);
    SetBpm10(1200);
    running = true;
    x_drop = 0; x_ret = 0;
    ext_sync = false;
    ext_ppqn = 1;
    ResetPosition();
  }

  FLASHMEM void SetBpm10(int b) {
    bpm10 = b < kBpm10Min ? kBpm10Min : (b > kBpm10Max ? kBpm10Max : b);
    // beats per tick = bpm * tick_seconds / 60 = bpm10 * 1e-7 (tick = 60 us)
    inc_ = (uint32_t)(((uint64_t)bpm10 << 32) / 10000000ULL);
  }

  FLASHMEM void SetRatio(int l, int idx) {
    lane[l].ratio = (uint8_t)(idx < 0 ? 0 : (idx >= kNumRatios ? kNumRatios - 1 : idx));
    st[l].resync = true;
  }

  FLASHMEM void ApplyPreset(int l, int idx) {
    LaneSettings &ls = lane[l];
    idx = idx < 0 ? 0 : (idx >= kNumEuclid ? kNumEuclid - 1 : idx);
    ls.preset = (uint8_t)idx;
    if (idx != kEuclidCustom) {
      ls.steps = kEuclid[idx].steps;
      ls.pulses = kEuclid[idx].pulses;
      ls.rot = kEuclid[idx].rot;
    }
    eff[l] = lane[l];
    BeginCycle(l);
  }

  // Manual euclid edit: marks the preset as CUSTOM (or OFF when steps = 0).
  FLASHMEM void SetEuclid(int l, int steps, int pulses, int rot) {
    LaneSettings &ls = lane[l];
    if (steps < 0) steps = 0;
    if (steps > 32) steps = 32;
    if (pulses < 0) pulses = 0;
    if (pulses > steps) pulses = steps;
    if (steps > 0) { if (rot < 0) rot = 0; if (rot >= steps) rot = steps - 1; } else rot = 0;
    ls.steps = (uint8_t)steps; ls.pulses = (uint8_t)pulses; ls.rot = (uint8_t)rot;
    ls.preset = steps == 0 ? kEuclidOff : kEuclidCustom;
    eff[l] = lane[l];
    BeginCycle(l);
  }

  // Call after a lane's scale or root changed in the quantizer.
  void ScaleChanged(int l) { if (l >= 0 && l < kLanes) anchor_key_[l] = 0; }

  // Back to step 1 on every lane. clear_drift = false keeps any drifted pattern (used by stop).
  void ResetPosition(bool clear_drift = true) {
    ++resets;                                 // MIDI out (v8.3): a reset while running sends Start
    for (int i = 0; i < kLanes; ++i) anchor_key_[i] = 0;
    beat = 0; frac = 0;
    last_beat_ = 0;
    if (x_ret) { x_drop = 0; x_ret = 0; }     // a restart is the bar's 1: the X lanes come back
    for (int i = 0; i < kLanes; ++i) if (pend_[i]) { lane[i].seed = pend_seed_[i]; pend_[i] = 0; }   // and waiting seeds land
    ext_idx_ = 0; ext_synced_once_ = false;   // next clock pulse lands on position 0
    ApplyMods();
    for (int i = 0; i < kLanes; ++i) play_bank_[i] = eff[i].bank & 3;
    ApplyMods();
    for (int i = 0; i < kLanes; ++i) {        // back to the base pattern, unless it is locked
      pat_[i].last_adv = 0xFFFFFFFFu;
      if (!clear_drift || (eff[i].lock && pat_[i].valid)) continue;
      for (int k = 0; k < 32; ++k) pat_[i].gen[k] = 0;
      pat_[i].valid = false;
    }
    for (int i = 0; i < kLanes; ++i) {
      LaneState &s = st[i];
      s.cycle = 0; s.resync = true; s.held = s.prev_held = false; s.wait = 0; s.ph0 = 0;
      BeginCycle(i);
      // a lane nudged late is still before its step 1: it starts it when its own time gets there
      const LaneSettings &tl = eff[LeaderOf(i)];
      if (Feel(tl) && tl.nudge > 0) { s.cycle = 0xFFFFFFFFu; s.active = false; }
    }
  }

  // External clock pulse (one per call).
  void ExtPulse() {
    if (!running) return;                                 // stopped: clock pulses do not move anything
    uint32_t ppqn = ext_ppqn ? ext_ppqn : 1;
    if (ext_synced_once_) {
      // beats per tick = (1/ppqn beat) / ticks since last pulse
      uint32_t t = ext_ticks_ ? ext_ticks_ : 1;
      uint64_t i = (0x100000000ULL / ppqn) / t;
      // ignore silly values: keep roughly 5 BPM .. 420 BPM
      if (i >= 20000 && i <= 1800000) {
        // MIDI clock (24 a beat) is read in the main loop, so its pulses arrive with some jitter:
        // average the last few. A trigger clock (4 a beat) follows each pulse at once.
        ext_inc_ = (ppqn >= 24 && ext_have_period_) ? (uint32_t)((3ULL * ext_inc_ + i) / 4) : (uint32_t)i;
        ext_have_period_ = true;
      }
    }
    ext_ticks_ = 0;
    if (!ext_synced_once_) { ext_synced_once_ = true; ext_idx_ = 0; }
    else if (++ext_idx_ >= ppqn) { ext_idx_ = 0; beat = beat + 1 >= kSuperBeats ? 0 : beat + 1; }
    frac = (uint32_t)(((uint64_t)ext_idx_ << 32) / ppqn);
  }

  void StopExt() { ext_synced_once_ = false; }

  // MIDI clock out (v8.3): which of the 24 clocks a beat the master position is on. Counts up
  // through the song and back to 0 at a reset or when the beat counter wraps.
  int32_t MidiClock() const { return (int32_t)(beat * 24u + (uint32_t)(((uint64_t)frac * 24u) >> 32)); }

  // A rewind asked for by the screen code: done at the start of the next tick, so it never
  // happens halfway through one. 1 = back to step 1 keeping drift (stop), 2 = full reset.
  volatile uint8_t reset_req = 0;

  // Called once per ISR tick.
  void Tick() {
    if (reset_req) { const uint8_t r = reset_req; reset_req = 0; ResetPosition(r == 2); }
    if (running) {
      if (ext_sync) {
        uint32_t ppqn = ext_ppqn ? ext_ppqn : 1;
        ++ext_ticks_;
        if (ext_have_period_ && ext_synced_once_) {
          // stay inside this pulse's slot: never run past where the next pulse is due
          const uint64_t lo = ((uint64_t)ext_idx_ << 32) / ppqn;
          const uint64_t hi = ((uint64_t)(ext_idx_ + 1) << 32) / ppqn;   // may be 2^32
          uint64_t nf = (uint64_t)frac + ext_inc_;
          if (nf >= hi) nf = hi - 1;
          if (nf < lo) nf = lo;
          frac = (uint32_t)nf;
        }
      } else {
        uint64_t nf = (uint64_t)frac + inc_;
        frac = (uint32_t)nf;
        if (nf >> 32) beat = beat + 1 >= kSuperBeats ? 0 : beat + 1;
      }
    }
    ++ticks;
    entropy_ = entropy_ * 1664525u + 1013904223u + (uint32_t)cv_in[ticks & 7];   // ADC noise in
    new_beat_ = beat != last_beat_;
    if (new_beat_) {                         // a new beat
      last_beat_ = beat;
      if ((beat & 3) == 0) {                 // the bar's 1: X return, new seeds, bank switches
        if (x_ret) { x_drop = 0; x_ret = 0; }
        ApplyBar();
      }
    }
    if (!running) {                          // stopped: no bar to wait for
      if (x_ret) { x_drop = 0; x_ret = 0; }
      if (BarWork()) { ApplyBar(); for (int i = 0; i < kLanes; ++i) BeginCycle(i); }
    }
    if ((mod_div_++ & 7) == 0) ApplyMods();
    // swing and the X riser, worked out once per tick for every lane
    swing_at_ = swing > 50 ? (uint32_t)(((uint64_t)(swing > 75 ? 75 : swing) << 31) / 100) : 0;
    if (x_mark_) { x_mark_ = 0; x_at_ = Pos(); }
    if (x_drop) {                            // beats since X, 16.16, held at 16 (the longest riser)
      const uint64_t span = (uint64_t)kSuperBeats << 32, now = Pos();
      const uint64_t d = (now >= x_at_ ? now - x_at_ : now + span - x_at_) >> 16;
      x_beats_ = d > (16u << 16) ? (16u << 16) : (uint32_t)d;
    }
    for (int i = 0; i < kLanes; ++i) UpdateLane(i);
  }
  uint32_t last_beat_ = 0;

  // ---- seed rolls (v7.3) ---------------------------------------------------------------
  // A roll picks a truly random new seed for a lane's pattern (its leader's, for a follower).
  // It waits for the bar's 1, like bank switches and the X return, so it lands on the downbeat.
  // Each lane keeps its last 8 seeds: UndoSeed steps back through them. Locked lanes never roll.
  // The randomness comes from the CV inputs' ADC noise and the moment you press, so it is not
  // a fixed sequence. Stopped: a roll lands at once.
  uint32_t ticks = 0;
  static constexpr int kSeedHistory = 8;
  FLASHMEM bool RollSeed(int l) {
    const int pl = LeaderOf(l);
    if (lane[pl].lock) return false;
    const uint16_t cur = TargetSeed(pl);
    PushHistory(pl, cur);
    uint16_t n;
    do { n = (uint16_t)(Mix(entropy_ ^ (++rolls_ * 0x9E3779B9u) ^ ((uint32_t)pl << 24)) >> 8); } while (n == cur);
    pend_seed_[pl] = n; pend_[pl] = n != lane[pl].seed;
    return true;
  }
  // A seed typed in by number (PATTERN page, v7.7): waits for the bar's 1 like a roll and goes
  // into the same history, so a turn back undoes it. Locked lanes refuse.
  FLASHMEM bool SetSeed(int l, uint16_t v) {
    const int pl = LeaderOf(l);
    if (lane[pl].lock) return false;
    const uint16_t cur = TargetSeed(pl);
    if (v == cur) return true;
    PushHistory(pl, cur);
    pend_seed_[pl] = v; pend_[pl] = v != lane[pl].seed;
    return true;
  }
  FLASHMEM bool UndoSeed(int l) {
    const int pl = LeaderOf(l);
    if (lane[pl].lock || hist_n_[pl] == 0) return false;
    const uint16_t back = hist_[pl][--hist_n_[pl]];
    pend_seed_[pl] = back; pend_[pl] = back != lane[pl].seed;
    return true;
  }
  // FREAKOUT: every lane with its own pattern rolls a new seed on the next bar (locked ones keep theirs).
  FLASHMEM int Freakout() {
    int n = 0;
    for (int i = 0; i < kLanes; ++i) if (LeaderOf(i) == i && RollSeed(i)) ++n;
    freakout_at = ticks;
    return n;
  }
  uint32_t freakout_at = 0;                   // when the last FREAKOUT was pressed (for the screen)
  bool SeedPending(int l) const { return pend_[LeaderOf(l)] != 0; }
  uint16_t TargetSeed(int l) const { const int pl = LeaderOf(l); return pend_[pl] ? pend_seed_[pl] : lane[pl].seed; }
  int SeedHistory(int l) const { return hist_n_[LeaderOf(l)]; }   // used by the tests
  void CancelSeed(int l) { pend_[l] = 0; }                         // used by the tests

  // Preset kits: whole-engine starting points.
  //   kit 0  DRUMS   4 trigger lanes (euclid presets) + 4 CV lanes (LFO / random)
  //   kit 1  ACID    a 3PO gate + its PITCH lane (lane 2 follows lane 1) + a backbeat and a
  //                  4FLOOR kick (lanes 3 and 4) + 4 CV lanes
  static constexpr int kNumKits = 2;
  static const char *KitName(int k) { return k == 1 ? "ACID" : "DRUMS"; }

  uint8_t default_scale = 0;     // wrapper sets these to real firmware scale indexes
  uint8_t acid_scale = 0;

  FLASHMEM void LoadKit(int k) {
    struct K { uint8_t type, shape; int n, d; uint8_t pre, w; int8_t lv, off; uint8_t prob; };
    static const K kit[kLanes] JF_FLASH(kit) = {
      {TYPE_TRIG, SHAPE_GATE,       4, 1, 1, 10, 50, 0, 100},   // kick: 4-on-floor on 16ths
      {TYPE_TRIG, SHAPE_GATE,       4, 1, 2, 10, 50, 0, 100},   // offbeat hat
      {TYPE_TRIG, SHAPE_GATE,       4, 1, 3, 10, 50, 0, 100},   // backbeat
      {TYPE_TRIG, SHAPE_GATE,       4, 1, 5, 10, 50, 0, 60},    // 16th ghost notes
      {TYPE_CV,   SHAPE_SINE,       1, 4, 0, 50, 100, 0, 100},  // one slow sine per bar, +-10 V
      {TYPE_CV,   SHAPE_TRIANGLE,   1, 8, 0, 50, 100, 0, 100},
      {TYPE_CV,   SHAPE_SMOOTH_RANDOM, 1, 2, 0, 80, 60, 0, 100},
      {TYPE_CV,   SHAPE_RANDOM,     1, 1, 0, 50, 100, 0, 100},
    };
    for (int i = 0; i < kLanes; ++i) {
      LaneSettings &ls = lane[i];
      const LaneSettings keep = ls;            // a kit keeps the lane's seeds, bank and X drop
      ls = LaneSettings();
      ls.seed = keep.seed; ls.bank = keep.bank;
      ls.xdrop = keep.xdrop;                   // and its X drop choice (a performance setup)
      for (int b = 0; b < 4; ++b) ls.seeds[b] = keep.seeds[b];
      ls.scale = default_scale;
      ls.type = kit[i].type;
      ls.shape = kit[i].shape;
      ls.ratio = (uint8_t)FindRatio(kit[i].n, kit[i].d);
      ls.width = kit[i].w; ls.level = kit[i].lv; ls.offset = kit[i].off;
      ls.prob = kit[i].prob;
      ApplyPreset(i, kit[i].pre);
      st[i].resync = true;
    }
    if (k == 1) {
      LaneSettings &g = lane[0];             // the note gate
      g.type = TYPE_GATE; g.shape = SHAPE_GATE; g.src = SRC_3PO;
      g.ratio = (uint8_t)FindRatio(4, 1);
      g.width = 50; g.level = 30; g.prob = 100;
      g.preset = kEuclidOff; g.steps = 16; g.pulses = 0; g.rot = 0;
      g.density = 3; g.accent = 50; g.tie = 50;
      LaneSettings &p = lane[1];             // the pitch lane: follows lane 1's pattern
      p.type = TYPE_CV; p.shape = SHAPE_PITCH; p.follow = 1;
      p.preset = kEuclidOff; p.steps = 0; p.pulses = 0; p.rot = 0;
      p.range = 7; p.trans = 0; p.oct = 0; p.slew = 40; p.level = 50; p.offset = 0;
      p.octj = 10; p.repeat = 15; p.bias = 30;      // a little 303: octave jumps, repeats, root/fifth
      p.scale = acid_scale;
      p.ratio = g.ratio;
      lane[2].ratio = (uint8_t)FindRatio(4, 1);
      ApplyPreset(3, 1);                     // v8.3: lane 4 a kick on every beat (4FLOOR), every one plays
      lane[3].prob = 100;
      for (int i = 0; i < kLanes; ++i) st[i].resync = true;
    }
  }

  // For the pattern view: the pattern a lane is playing (its leader's) and where it is.
  FLASHMEM bool PatternOf(int l, uint32_t &gate, uint32_t &acc, uint32_t &tie, int &len, int &pos) const {
    const int pl = LeaderOf(l);
    const PatCache &c = pat_[pl];
    if (!c.valid) return false;
    gate = c.gate; acc = c.acc; tie = c.tie; len = c.len; pos = st[l].step_pos;
    return true;
  }

  // Saving (v8.3): a locked lane's pattern as it is, drift included, so a load plays it exactly.
  struct PatternSave { uint32_t gate, acc, tie; uint8_t len; uint16_t seed; uint8_t gen[32]; };
  bool GetPattern(int l, PatternSave &o) const {
    const PatCache &c = pat_[l];
    if (!lane[l].lock || !c.valid) return false;
    o.gate = c.gate; o.acc = c.acc; o.tie = c.tie; o.len = c.len; o.seed = c.seed;
    for (int k = 0; k < 32; ++k) o.gen[k] = c.gen[k];
    return true;
  }
  void ForgetPatterns() {
    for (int i = 0; i < kLanes; ++i) {
      pat_[i].valid = false; pat_[i].last_adv = 0xFFFFFFFFu;
      for (int k = 0; k < 32; ++k) pat_[i].gen[k] = 0;
    }
  }
  void SetPattern(int l, const PatternSave &in) {
    PatCache &c = pat_[l];
    c.gate = in.gate; c.acc = in.acc; c.tie = in.tie; c.seed = in.seed;
    c.len = (uint8_t)(in.len < 1 ? 1 : (in.len > 32 ? 32 : in.len));
    for (int k = 0; k < 32; ++k) c.gen[k] = in.gen[k];
    c.key = PatKey(lane[l], l); c.valid = true; c.last_adv = 0xFFFFFFFFu;
  }

  // For the pattern view of a PITCH lane: the scale degree (0..RG) and octave jump (-1, 0, +1)
  // that step `pos` plays, worked out the same way the tick does. Returns false if there is
  // no pattern yet. The screen calls this, so it never fills the root/fifth cache.
  FLASHMEM bool StepNote(int l, int pos, int &deg, int &jump) const {
    const int pl = LeaderOf(l);
    const PatCache &c = pat_[pl];
    if (!c.valid || pos < 0 || pos >= c.len) return false;
    deg = NoteDegree(l, pl, c.seed, c, pos, eff[l], jump, false);
    return true;
  }

  // Length of one beat in seconds as the clock is running now, internal or external.
  // For the FX page's echo and repeat; held to 0.2 .. 1.5 s.
  float BeatSeconds() const {
    const uint32_t i = (ext_sync && ext_have_period_) ? ext_inc_ : inc_;
    const float s = i ? 4294967296.f * (kTickMicros * 1e-6f) / (float)i : 0.5f;
    return s < 0.2f ? 0.2f : (s > 1.5f ? 1.5f : s);
  }

 private:
  uint32_t mod_div_ = 0;
  bool new_beat_ = false;                     // this tick is the first of a beat (Restart)
  uint32_t swing_at_ = 0;                     // where the off-beat 16th starts in an 8th (2^31 = the 8th), 0 = straight
  volatile uint8_t x_mark_ = 0;               // X was pressed: the next tick sets x_at_
  uint64_t x_at_ = 0;                         // where X took the lanes out (Pos)
  uint32_t x_beats_ = 0;                      // beats since then, 16.16 (the riser)
  uint32_t entropy_ = 0x6A09E667u, rolls_ = 0;
  uint16_t pend_seed_[kLanes] = {0};
  uint8_t pend_[kLanes] = {0};
  uint16_t hist_[kLanes][kSeedHistory] = {};
  uint8_t hist_n_[kLanes] = {0};
  FLASHMEM void PushHistory(int pl, uint16_t v) {
    if (hist_n_[pl] == kSeedHistory) { for (int k = 1; k < kSeedHistory; ++k) hist_[pl][k - 1] = hist_[pl][k]; --hist_n_[pl]; }
    hist_[pl][hist_n_[pl]++] = v;
  }
  // Something waits for the bar's 1: a rolled seed, or a bank switch (BK, global BANK, CV on BK).
  bool BarWork() const {
    for (int i = 0; i < kLanes; ++i) {
      if (pend_[i]) return true;
      if (LeaderOf(i) == i && !eff[i].lock && (eff[i].bank & 3) != play_bank_[i]) return true;
    }
    return false;
  }
  // The bar's 1: waiting seeds and bank switches land. A new seed or bank starts undrifted.
  // A follower always switches with its leader. Locked lanes wait until they are unlocked.
  void ApplyBar() {
    bool any = false;
    for (int i = 0; i < kLanes; ++i) {
      if (!pend_[i] || lane[i].lock) continue;
      lane[i].seed = pend_seed_[i]; pend_[i] = 0; any = true;
      for (int k = 0; k < 32; ++k) pat_[i].gen[k] = 0;
      pat_[i].last_adv = st[i].cycle;
    }
    if (any) ApplyMods();
    for (int pl = 0; pl < kLanes; ++pl) {
      if (LeaderOf(pl) != pl || eff[pl].lock || (eff[pl].bank & 3) == play_bank_[pl]) continue;
      play_bank_[pl] = eff[pl].bank & 3; any = true;
      for (int k = 0; k < kLanes; ++k) if (LeaderOf(k) == pl && k != pl) play_bank_[k] = play_bank_[pl];
      for (int k = 0; k < 32; ++k) pat_[pl].gen[k] = 0;
      pat_[pl].last_adv = st[pl].cycle;
    }
    if (any) ApplyMods();
  }
  float cv_f_[kLanes] = {0};                    // smoothed CV
  uint8_t play_bank_[kLanes] = {0};           // the bank each lane is playing now
  int last_[kLanes][JM_COUNT] = {};            // hysteresis memory, see ApplyMods
  bool has_last_[kLanes][JM_COUNT] = {};

  static int GetMod(const LaneSettings &l, int p) {
    switch (p) {
      case JM_DENSITY: return l.density;
      case JM_RANGE:   return l.range;
      case JM_PROB:    return l.prob;
      case JM_LEVEL:   return l.level;
      case JM_OFFSET:  return l.offset;
      case JM_WIDTH:   return l.width;
      case JM_SLEW:    return l.slew;
      case JM_ACCENT:  return l.accent;
      case JM_TIE:     return l.tie;
      case JM_PULSES:  return l.pulses;
      case JM_SEED:    return l.seed;
      case JM_BANK:    return l.bank;
      case JM_OCTJ:    return l.octj;
      case JM_REPEAT:  return l.repeat;
      case JM_BIAS:    return l.bias;
      case JM_SKEW:    return l.skew;
      case JM_ATTACK:  return l.att;
      case JM_DECAY:   return l.dec;
      case JM_DRIFT:   return l.drift;
      default:          return 0;
    }
  }
  static void SetMod(LaneSettings &l, int p, int v) {
    switch (p) {
      case JM_DENSITY: l.density = (uint8_t)v; break;
      case JM_RANGE:   l.range = (uint8_t)v; break;
      case JM_PROB:    l.prob = (uint8_t)v; break;
      case JM_LEVEL:   l.level = (int8_t)v; break;
      case JM_OFFSET:  l.offset = (int8_t)v; break;
      case JM_WIDTH:   l.width = (uint8_t)v; break;
      case JM_SLEW:    l.slew = (uint8_t)v; break;
      case JM_ACCENT:  l.accent = (uint8_t)v; break;
      case JM_TIE:     l.tie = (uint8_t)v; break;
      case JM_PULSES:  l.pulses = (uint8_t)v; break;
      case JM_SEED:    l.seed = (uint16_t)v; break;
      case JM_BANK:    l.bank = (uint8_t)v; break;
      case JM_OCTJ:    l.octj = (uint8_t)v; break;
      case JM_REPEAT:  l.repeat = (uint8_t)v; break;
      case JM_BIAS:    l.bias = (uint8_t)v; break;
      case JM_SKEW:    l.skew = (int8_t)v; break;
      case JM_ATTACK:  l.att = (uint8_t)v; break;
      case JM_DECAY:   l.dec = (uint8_t)v; break;
      case JM_DRIFT:   l.drift = (uint8_t)v; break;
      default: break;
    }
  }
  uint32_t inc_ = 0;
  uint32_t ext_inc_ = 0;
  uint32_t ext_ticks_ = 0;
  uint32_t ext_idx_ = 0;
  bool ext_have_period_ = false;
  bool ext_synced_once_ = false;

  // ---- patterns -----------------------------------------------------------
  // A pattern is up to 32 steps of gate / accent / tie bits, built once from the
  // leader lane's settings and cached. Like TB-3PO, the random stream does not
  // depend on density; density only moves the threshold, so with a fixed seed
  // raising density just ADDS hits.
  struct PatCache {
    uint32_t key = 0; bool valid = false; uint32_t gate = 0, acc = 0, tie = 0; uint8_t len = 16;
    uint16_t seed = 1;                      // the seed this pattern was built from (LOCK keeps it)
    uint8_t gen[32] = {0};                  // DRIFT: how many times each step has been re-rolled
    uint32_t last_adv = 0xFFFFFFFFu;        // the cycle at which drift last advanced
  };
  PatCache pat_[kLanes];

  static int DensityProb(int d) {                 // TB-3PO: 10 + busyness * 14 (TB-3PO shows it as |-7..+7|)
    int p = 10 + d * 14;
    return p > 100 ? 100 : p;
  }

  static uint32_t PatKey(const LaneSettings &p, int pl) {
    uint32_t k = Mix(((uint32_t)p.seed << 8) ^ (uint32_t)pl);
    k = Mix(k ^ ((uint32_t)p.src | (uint32_t)p.density << 8 | (uint32_t)p.accent << 16 | (uint32_t)p.tie << 24));
    k = Mix(k ^ ((uint32_t)p.steps | (uint32_t)p.pulses << 8 | (uint32_t)p.rot << 16));
    return k;
  }

  void BuildPattern(int pl) {
    const LaneSettings &p = eff[pl];
    PatCache &c = pat_[pl];
    const uint32_t key = PatKey(p, pl);
    if (c.valid && (p.lock || c.key == key)) return;      // LOCK keeps the pattern as it is
    c.key = key; c.valid = true; c.seed = p.seed;
    const int len = p.steps ? p.steps : 16;                    // 1..32
    c.len = (uint8_t)len;
    const uint32_t dp = (uint32_t)DensityProb(p.density);
    // accents and ties are rarer right after one (TB-3PO's "less consecutive" rule)
    const uint32_t ap = 16u * p.accent / 50u, apc = 7u * p.accent / 50u;
    const uint32_t tp = 18u * p.tie / 50u,    tpc = 10u * p.tie / 50u;
    uint32_t g = 0, a = 0, t = 0;
    bool la = false, lt = false;
    for (int i = 0; i < len; ++i) {
      bool hit;
      if (p.src == SRC_3PO) hit = (Rand32(p.seed, pl, (uint32_t)i | (uint32_t)c.gen[i] << 5, 10) % 100) < dp;
      else hit = EuclidHit((uint32_t)i, p.steps, p.pulses, p.rot);
      // 3PO rolls an accent and a tie on every step, as TB-3PO does. A Euclid pattern is sparse, so
      // it rolls them only on its hits (v7.4): AC and TI then give about the same rate per played
      // step on both sources. Rests carry no accent or tie; la / lt keep the last hit's roll for
      // the "less consecutive" rule.
      bool ai = false, ti = false;
      if (p.src == SRC_3PO || hit) {
        la = (Rand32(p.seed, pl, (uint32_t)i | (uint32_t)c.gen[i] << 5, 11) % 100) < (la ? apc : ap);
        lt = (Rand32(p.seed, pl, (uint32_t)i | (uint32_t)c.gen[i] << 5, 12) % 100) < (lt ? tpc : tp);
        ai = la; ti = lt;
      }
      g |= (uint32_t)hit << i; a |= (uint32_t)ai << i; t |= (uint32_t)ti << i;
    }
    c.gate = g; c.acc = a; c.tie = t;
  }

  void BeginCycle(int i) {
    const int pl = LeaderOf(i);
    const LaneSettings &ls = eff[i];
    const LaneSettings &p = eff[pl];
    LaneState &s = st[i];
    PatCache &c = pat_[pl];
    const uint32_t idx = p.loop ? s.cycle % p.loop : s.cycle;
    // Seed and bank changes are applied on the bar's 1 by ApplyBar (in Tick), not here.
    BuildPattern(pl);
    const uint16_t sd = c.seed;                                // locked lanes keep their seed for notes too
    // DRIFT: at the start of each pass, re-roll some steps. Whichever lane gets here first
    // (leader or follower) does it, so a follower always sees the same pattern as its leader.
    if (p.drift && !p.lock && s.cycle > 0 && idx % c.len == 0 && c.last_adv != s.cycle) {
      c.last_adv = s.cycle;
      for (int k = 0; k < c.len; ++k)
        if ((Rand32(sd, pl, (uint32_t)k, 20 + (s.cycle & 0xFFFF) * 4) % 100) < p.drift) ++c.gen[k];
      c.valid = false;
      BuildPattern(pl);
    }
    uint32_t pos = idx % c.len;
    if (p.src == SRC_3PO) pos = (pos + p.rot) % c.len;         // euclid applies rot itself
    const uint32_t prev_pos = pos == 0 ? (uint32_t)c.len - 1 : pos - 1;
    s.step_pos = (uint8_t)pos;

    const bool hit = (c.gate >> pos) & 1;
    // TB-3PO rule: a step sounds if it is gated OR the step before it slid
    const bool prev_slid = (c.tie >> prev_pos) & 1;
    bool sounds = hit || prev_slid;
    // probability thins every sounding step, tied ones included, so PB 0 is silence
    if (sounds && p.prob < 100) sounds = (Rand32(sd, pl, idx, 1) % 100) < p.prob;

    s.slide_in = s.prev_held;                                  // last step held its gate into this one
    s.active = sounds;
    s.accent = sounds && ((c.acc >> pos) & 1);
    s.held = sounds && ls.type != TYPE_TRIG && ((c.tie >> pos) & 1);   // TRIG ties add hits, they do not hold

    s.rnd_cur = RandQ15(sd, i, idx);
    const uint32_t pidx = p.loop ? (idx == 0 ? p.loop - 1 : idx - 1) : idx - 1;
    s.rnd_prev = RandQ15(sd, i, pidx);

    if (ls.type == TYPE_CV && ls.shape == SHAPE_PITCH && sounds) {
      // a new note: a seeded scale degree, 0..range, through the lane's scale
      int jump = 0;
      const int deg = NoteDegree(i, pl, sd, c, (int)pos, ls, jump);
      const int note = 64 + deg + ls.trans;
      int32_t cv = (pitch_fn ? pitch_fn : ChromaticPitch)(i, note);
      cv += (int32_t)(ls.oct + jump) * raw_per_volt;
      if (cv < out_min) cv = out_min;
      if (cv > out_max) cv = out_max;
      s.pitch_target = cv;
      if (!s.slide_in || ls.slew == 0) s.pitch_cur = (int64_t)cv * 256;   // jump; slides glide
    }
  }

  // The note of pattern step `pos` on pitch lane i, as a scale degree above the root.
  // Every choice is a hash of (seed, step), so a loop, a lock or a bank plays the same
  // melody every time.
  //   RP: walk back while each step says "repeat the one before", then use that step's note
  //   BI: pull the note to the nearest root or fifth inside the range
  //   OJ: +-1 octave on this step only (returned in `jump`)
  int NoteDegree(int i, int pl, uint16_t sd, const PatCache &c, int pos, const LaneSettings &ls, int &jump, bool fill = true) const {
    const int len = c.len ? c.len : 16;
    auto key = [&](int k) { return (uint32_t)k | (uint32_t)c.gen[k] << 5; };
    int src = pos;
    if (ls.repeat) {
      bool found = false;
      for (int n = 0; n < len; ++n) {
        if ((Rand32(sd, pl, key(src), 14) % 100) >= ls.repeat) { found = true; break; }
        src = src == 0 ? len - 1 : src - 1;
      }
      if (!found) src = 0;                      // every step repeats: the whole pass is one note
    }
    int deg = (int)(Rand32(sd, pl, key(src), 13) % (uint32_t)(ls.range + 1));
    if (ls.bias && (Rand32(sd, pl, key(src), 17) % 100) < ls.bias) deg = NearestAnchor(i, deg, ls.range, fill);
    jump = 0;
    if (ls.octj && (Rand32(sd, pl, key(pos), 15) % 100) < ls.octj)
      jump = (Rand32(sd, pl, key(pos), 16) & 1) ? 1 : -1;
    return deg;
  }

  // Nearest degree (0..range) whose pitch is the root or the fifth, in any octave.
  // Works for any scale: it asks the quantizer what each degree sounds like. The answer is
  // cached per lane and only worked out again when the scale or root changes (25 quantizer calls,
  // once); after that a note needs no quantizer call here.
  int NearestAnchor(int i, int deg, int range, bool fill = true) const {
    const uint32_t key = 1u | (uint32_t)eff[i].scale << 8 | (uint32_t)eff[i].root << 16;   // not range: CV may move it
    if (anchor_key_[i] != key && !fill) return deg;     // the screen never fills the cache (the tick owns it)
    if (anchor_key_[i] != key) {
      const PitchFn f = pitch_fn ? pitch_fn : ChromaticPitch;
      const int32_t semi = raw_per_volt / 12, root = f(i, 64);
      uint32_t m = 1;                                    // degree 0 is always the root
      for (int d = 1; d <= 24; ++d) {                  // all degrees once; range only limits the search
        int32_t iv = (f(i, 64 + d) - root) % raw_per_volt;
        if (iv < 0) iv += raw_per_volt;
        const int semis = (int)((iv + semi / 2) / semi) % 12;
        if (semis == 0 || semis == 7) m |= 1u << d;
      }
      anchor_key_[i] = key; anchor_mask_[i] = m;
    }
    int best = 0, best_d = 1000;
    for (int d = 0; d <= range; ++d) {
      if (!((anchor_mask_[i] >> d) & 1)) continue;
      const int dist = d > deg ? d - deg : deg - d;
      if (dist < best_d) { best_d = dist; best = d; }
    }
    return best;
  }
  mutable uint32_t anchor_key_[kLanes] = {0};
  mutable uint32_t anchor_mask_[kLanes] = {0};

  // Beats per tick, 2^32 = one beat, as the clock runs now (internal or external).
  uint32_t CurInc() const { return (ext_sync && ext_have_period_) ? ext_inc_ : inc_; }
  // Swing: bends the time inside each 8th note so its second 16th starts at swing_at_ instead of
  // halfway. Both 16ths still fill the 8th, and the 8th notes themselves do not move.
  uint32_t SwingWarp(uint32_t f) const {
    const uint32_t half = f & 0x80000000u, x = f & 0x7FFFFFFFu;
    const uint64_t a = swing_at_;
    const uint64_t w = x < a ? (uint64_t)x * 0x40000000u / a
                             : 0x40000000u + (uint64_t)(x - a) * 0x40000000u / (0x80000000u - a);
    return half | (uint32_t)w;
  }
  // The step that is due starts now.
  void Begin(int i) {
    LaneState &s = st[i];
    s.prev_held = s.held;
    ++s.cycle;
    BeginCycle(i);
    s.since = 0;
    s.wait = 0;
  }

  void UpdateLane(int i) {
    const LaneSettings &ls = eff[i];
    LaneState &s = st[i];
    const int pl = LeaderOf(i);
    const LaneSettings &tl = eff[pl];                         // timing comes from the leader
    const Ratio &r = kRatios[tl.ratio];
    const bool cvshape = ls.type == TYPE_CV && ls.shape != SHAPE_PITCH;
    const bool feel = Feel(tl);
    uint32_t b = beat, f = frac;
    if (feel && tl.nudge) {                  // the lane's time runs this far behind (late) or ahead
      const int64_t span = (int64_t)kSuperBeats << 32;
      int64_t pos = (int64_t)Pos() - (int64_t)tl.nudge * 50 * (int64_t)CurInc() / 3;   // ms * 1000 / 60 us ticks
      if (pos < 0) pos += span; else if (pos >= span) pos -= span;
      b = (uint32_t)(pos >> 32); f = (uint32_t)pos;
    }
    if (swing_at_ && r.den == 1 && r.num >= 4 && !(r.num & (r.num - 1))) f = SwingWarp(f);   // x4, x8 ...
    uint32_t ph = LanePhase(b, f, r.num, r.den);
    ph += (uint32_t)(((uint64_t)tl.phase * 0xFFFFFFFFULL) / 100);   // phase offset
    ph -= s.ph0;
    // Restart: on each beat a CV shape with its own timing may start its cycle again from here
    const bool restart = new_beat_ && running && cvshape && pl == i && ls.restart
                         && Rand32(ls.seed, i, beat, 31) % 100u < ls.restart;
    if (restart) { s.ph0 += ph; ph = 0; }
    if (s.resync) {
      s.resync = false;
      s.since = 0;
      s.wait = 0;
    } else if (restart || (ph < s.last_phase && s.last_phase - ph > 0x80000000u)) {   // a new cycle
      if (s.wait) Begin(i);                  // a step still waiting for Humanize starts first
      const uint32_t w = feel && tl.human ? Rand32(1, pl, s.cycle + 1, 30) % ((uint32_t)tl.human * 50u / 3u + 1u) : 0;
      if (w) s.wait = (uint16_t)w;           // Humanize: this step starts w ticks late (a follower the same)
      else Begin(i);
    } else if (s.wait) {
      if (--s.wait == 0) Begin(i);
    } else if (s.since < 0xFFFFFFF0u) {
      ++s.since;
    }
    s.last_phase = ph;
    s.phase = ph;
    const bool waiting = s.wait != 0;        // the last step has ended, the next one has not begun
    if (waiting && cvshape) return;          // a CV shape holds its value

    const bool on = running && !ls.mute && !(x_drop && ls.xdrop);
    const int64_t fs = (int64_t)raw_per_volt * 10;
    int64_t o = 0;

    if (ls.type == TYPE_CV && ls.shape == SHAPE_PITCH) {
      // glide toward the target; a plain jump when not sliding
      if (s.pitch_cur != ((int64_t)s.pitch_target * 256)) {
        const int64_t err = ((int64_t)s.pitch_target * 256) - s.pitch_cur;
        const int64_t a = 65536 / (1 + (int64_t)ls.slew * 25);
        s.pitch_cur += (err * a) >> 16;
        if (err < 256 && err > -256) s.pitch_cur = (int64_t)s.pitch_target * 256;
      }
      o = on ? (s.pitch_cur >> 8) + (int64_t)ls.offset * fs / 100 : (int64_t)ls.offset * fs / 100;
    } else if (ls.type == TYPE_CV) {
      int32_t v = 0;
      if (on && s.active) v = EvalShape(ls, s, ph);
      o = (int64_t)ls.offset * fs / 100 + ((int64_t)ls.level * fs / 100) * LevelGain(i) / 65536 * v / 32767;
    } else {
      // TRIG and GATE: a gate with an optional accent (double level, like TB-3PO's 3 V / 6 V)
      bool high = false;
      if (on && s.active) {
        const float p = (float)ph * (1.0f / 4294967296.0f);
        if (ls.type == TYPE_TRIG) {
          // width is milliseconds; never longer than half a step
          const uint32_t max_ticks = (uint32_t)ls.width * 50u / 3u;     // ms * 1000 / 60 us
          high = !waiting && s.since < max_ticks && p < 0.5f;
        } else {
          float w = ls.width / 100.0f;
          if (w < 0.01f) w = 0.01f;
          high = s.held || (!waiting && p < w);   // waiting: only a tie holds on
        }
      }
      int lv = ls.level;
      if (s.accent) lv *= 2;
      o = high ? (int64_t)lv * fs / 100 : 0;
    }
    if (o < out_min) o = out_min;
    if (o > out_max) o = out_max;
    out[i] = (int32_t)o;
  }

 public:
  // Riser: how much of its level a CV shape plays now, 65536 = all. Below 65536 only while the X
  // lanes are out and it has a riser (it then ramps from 0 over its bars).
  int32_t LevelGain(int l) const {
    const LaneSettings &ls = eff[l];
    if (!x_drop || !ls.riser || ls.type != TYPE_CV || ls.shape == SHAPE_PITCH) return 65536;
    const uint32_t g = x_beats_ / (4u * (uint32_t)RiserBars(ls.riser));
    return g > 65536u ? 65536 : (int32_t)g;
  }
  // One point of a CV shape, -32767..32767, at phase ph of the cycle. Also used by the scope.
  // Attack and decay (% of the cycle) set where the shape runs: its first half (the rise)
  // takes the first `att` %, its second half (the fall) the next `dec` %, and for the rest of
  // the cycle the shape holds where it ended (a rest). Over 100 % in total, both shrink to fit.
  // Then skew bends the shape inside that window: the first half of the shape is squeezed into
  // the first (50 + skew/2) % and the second half into the rest. 50 / 50 / 0 = as drawn.
  static int32_t EvalShape(const LaneSettings &ls, const LaneState &s, uint32_t ph) {
    float p = (float)ph * (1.0f / 4294967296.0f);
    if (ls.att != 50 || ls.dec != 50) {
      float a = (float)(ls.att ? ls.att : 1) * 0.01f, d = (float)(ls.dec ? ls.dec : 1) * 0.01f;
      const float t = a + d;
      if (t > 1.0f) { a /= t; d /= t; }
      if (p < a) p = 0.5f * p / a;
      else if (p < a + d) p = 0.5f + 0.5f * (p - a) / d;
      else p = 0.99999f;                                  // rest: the very end of the shape
    }
    if (ls.skew) {
      const float a = 0.5f + (float)ls.skew * 0.0049f;            // 0.01 .. 0.99
      p = p < a ? 0.5f * p / a : 0.5f + 0.5f * (p - a) / (1.0f - a);
    }
    float w = ls.width / 100.0f;
    if (w < 0.01f) w = 0.01f;
    if (w > 1.0f) w = 1.0f;
    float v = 0.0f;
    switch (ls.shape) {
      case SHAPE_GATE:     v = p < w ? 1.0f : 0.0f; break;
      case SHAPE_RATCHET2: { float q = p * 2.0f; q -= floorf(q); v = q < w ? 1.0f : 0.0f; } break;
      case SHAPE_RATCHET4: { float q = p * 4.0f; q -= floorf(q); v = q < w ? 1.0f : 0.0f; } break;
      case SHAPE_TRIANGLE: {
        float pk = w < 0.02f ? 0.02f : (w > 0.98f ? 0.98f : w);
        float t = p < pk ? p / pk : (1.0f - p) / (1.0f - pk);
        v = 2.0f * t - 1.0f;                       // starts at the bottom
      } break;
      case SHAPE_TRAPEZOID: {
        float rise = (1.0f - w) * 0.5f;
        if (rise < 0.005f) v = 1.0f;
        else if (p < rise) v = p / rise;
        else if (p < rise + w) v = 1.0f;
        else v = (1.0f - p) / rise;
        if (v < 0.0f) v = 0.0f;
      } break;
      case SHAPE_SINE:     v = sinf(6.2831853f * p); break;
      case SHAPE_RAMP_UP:   v = 2.0f * p - 1.0f; break;
      case SHAPE_RAMP_DOWN: v = 1.0f - 2.0f * p; break;
      case SHAPE_SQUARE:    v = p < w ? 1.0f : -1.0f; break;
      case SHAPE_HUMP: {
        float pk = w < 0.02f ? 0.02f : (w > 0.98f ? 0.98f : w);
        float q = p < pk ? 0.5f * p / pk : 0.5f + 0.5f * (p - pk) / (1.0f - pk);
        v = sinf(3.14159265f * q);
      } break;
      case SHAPE_EXP_ENV:  { if (p < w) { float x = 1.0f - p / w; v = x * x * x; } } break;
      case SHAPE_LOG_ENV:  { if (p < w) { float x = 1.0f - p / w; v = 1.0f - x * x * x; } } break;
      case SHAPE_RANDOM:   v = (float)s.rnd_cur * (1.0f / 32767.0f); break;
      case SHAPE_SMOOTH_RANDOM: {
        float x = p / w; if (x > 1.0f) x = 1.0f;
        x = x * x * (3.0f - 2.0f * x);
        v = ((float)s.rnd_prev + ((float)s.rnd_cur - (float)s.rnd_prev) * x) * (1.0f / 32767.0f);
      } break;
      default: break;
    }
    if (v > 1.0f) v = 1.0f;
    if (v < -1.0f) v = -1.0f;
    return (int32_t)(v * 32767.0f);
  }
};

}  // namespace jf

#endif  // JF_ENGINE_H_
