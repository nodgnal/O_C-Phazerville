// Freakout FX - audio maths. Plain C++ (no Teensy code) so it can be tested on a computer.
// Signal path: input -> break repeat -> DJ filter -> (+ dub echo) -> level.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

namespace fx {

constexpr int kEchoDivs = 4;
constexpr int kRepeatDivs = 3;
constexpr float kEchoBeats[kEchoDivs] = { 0.25f, 0.5f, 0.75f, 1.0f };
constexpr float kRepeatBeats[kRepeatDivs] = { 0.25f, 0.5f, 1.0f };

struct Params {
  int filter = 0;       // -100..-1 low-pass, 0 off, 1..100 high-pass
  int reso = 0;         // 0..100
  int level = 100;      // 0..100 %, 100 = unity
  bool mono = false;    // true: left input feeds both sides
  int echo_div = 2;     // 1/16, 1/8, dotted 1/8, 1/4
  int feedback = 45;    // 0..95 %
  int send = 0;         // 0..100 % always sent to the echo (a throw sends 100%)
  int echo_level = 70;  // 0..100 %
  int repeat_div = 1;   // 1/16, 1/8, 1/4
  bool reverse = false;
  bool bypass = false;
  int drive = 0;                            // dirt, 0..100. Only Morph sets it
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
  p.drive = ClampI(p.drive, 0, 100);
  p.echo_level = ClampI(p.echo_level, 0, 100);
  p.repeat_div = ClampI(p.repeat_div, 0, kRepeatDivs - 1);
}

// Morph: one position, -100..+100, that takes the settings from where you left them towards a
// bigger sound. Below 0 is DARK (closes a low-pass and adds dirt), above 0 is LIFT (opens a
// high-pass). Both add resonance, echo send and feedback. It only ever adds: a setting already
// past the end value stays where it is. 0 returns the settings unchanged.
struct Flavour {
  int reso = 80, send = 80, feedback = 86;  // where each ends up at 100 %
  int echo_div = -1;                        // -1 keeps the FX page's echo time
};
static constexpr int kMorphFilter = 85;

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

inline Params Morph(const Params &base, int pos, const Flavour &fl = Flavour()) {
  Params p = base;
  const bool lift = pos > 0;
  const int m = ClampI(lift ? pos : -pos, 0, 100);
  if (m == 0) return p;
  const int a = MorphCurve(m);
  auto toward = [a](int from, int to) { return from + ((to - from) * a + (to >= from ? 500 : -500)) / 1000; };
  auto more = [&toward](int from, int to) { return toward(from, from > to ? from : to); };
  p.filter = toward(base.filter, lift ? (base.filter > kMorphFilter ? base.filter : kMorphFilter)
                                      : (base.filter < -kMorphFilter ? base.filter : -kMorphFilter));
  p.reso = more(base.reso, fl.reso);
  if (!lift && a > 600) {   // DARK: ease the resonance through the loud patch, back in full at 100 %
    const int top = base.reso > fl.reso ? base.reso : fl.reso;
    auto at = [&](int c) { return base.reso + ((top - base.reso) * c + 500) / 1000; };
    const int lo = at(600), mid = ClampI(at(900) - 8, lo, top);
    p.reso = a <= 900 ? lo + (mid - lo) * (a - 600) / 300 : mid + (top - mid) * (a - 900) / 100;
  }
  p.send = more(base.send, fl.send);
  p.feedback = more(base.feedback, fl.feedback);
  if (!lift) p.drive = toward(base.drive, 100);
  if (fl.echo_div >= 0) p.echo_div = fl.echo_div;
  return p;
}

// Soft drive. g = 0 is exactly the input; a half-scale peak stays at half scale at any g.
inline float Dirt(float v, float g) { return v * (1.f + 0.5f * g) / (1.f + g * (v < 0.f ? -v : v)); }

// A random flavour from a seed, kept inside limits that stay musical and can't run away.
inline Flavour RandomFlavour(uint32_t seed) {
  uint32_t x = seed * 2654435761u + 1u;
  auto pick = [&x](int lo, int hi) {
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return lo + (int)((x >> 8) % (uint32_t)(hi - lo + 1));
  };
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

class Core {
public:
  static constexpr int kChunk = 16;          // filter is retuned this often

  void Init(float sample_rate) {
    sr_ = sample_rate;
    smooth_ = 1.f - expf(-1.f / (0.020f * sr_));  // about 20 ms glide
    fast_ = 1.f / (0.004f * sr_);                 // 4 ms straight-line fades
    glide_ = 1.f - expf(-1.f / (0.120f * sr_));   // echo time bends like tape
    hp_c_ = 1.f - expf(-6.2831853f * 150.f / sr_);
    lp_c_ = 1.f - expf(-6.2831853f * 3500.f / sr_);
    Reset();
  }

  // echo: mono samples. rep: stereo, so it holds 2 * rep_frames samples.
  void SetBuffers(int16_t *echo, int echo_len, int16_t *rep, int rep_frames) {
    echo_ = echo; echo_len_ = echo ? echo_len : 0;
    rep_ = rep; rep_frames_ = rep ? rep_frames : 0;
  }

  // Only call while audio is not being processed.
  void Reset() {
    for (int c = 0; c < 2; ++c) ic1_[c] = ic2_[c] = 0.f;
    k_ = 0.f; r_ = 0.f; drive_ = 0.f; level_ = 1.f; wet_ = 0.f; on_ = 1.f; highpass_ = false;
    send_ = 0.f; elevel_ = 0.f; fb_ = 0.f; knee_ = 0.f; delay_ = 0.f; hp_ = lp_ = 0.f;
    echo_w_ = rep_w_ = 0; filled_ = 0; rep_mix_ = 0.f; looping_ = false;
    if (echo_) memset(echo_, 0, echo_len_ * sizeof(int16_t));
    if (rep_) memset(rep_, 0, rep_frames_ * 2 * sizeof(int16_t));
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

    const int rep_want = rep_ ? FitSamples(live.beat_s * kRepeatBeats[p.repeat_div], sr_, rep_frames_) : 0;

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

      // start a repeat once enough audio has been recorded
      if (rep_ && live.repeating && !looping_ && rep_mix_ == 0.f && filled_ >= rep_want) {
        looping_ = true;
        loop_end_ = rep_w_;
        loop_len_ = rep_want;
        loop_max_ = filled_;
        loop_pos_ = 0;
        loop_rev_ = p.reverse;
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

        // ---- break repeat ----
        if (looping_) {
          const bool hold = live.repeating;
          rep_mix_ += hold ? fast_ : -fast_;
          if (rep_mix_ > 1.f) rep_mix_ = 1.f;
          if (rep_mix_ <= 0.f) { rep_mix_ = 0.f; looping_ = false; filled_ = 0; }
          if (looping_) {
            int edge = loop_pos_ < loop_len_ - 1 - loop_pos_ ? loop_pos_ : loop_len_ - 1 - loop_pos_;
            const int fade = loop_len_ / 4 < 64 ? loop_len_ / 4 : 64;
            const float gain = edge >= fade ? 1.f : (float)edge / (float)fade;
            const int at = loop_rev_ ? loop_len_ - 1 - loop_pos_ : loop_pos_;
            int idx = loop_end_ - loop_len_ + at;
            if (idx < 0) idx += rep_frames_;
            for (int c = 0; c < 2; ++c) {
              const float s = Unpack16(rep_[2 * idx + c]) * gain;
              x[c] += (s - x[c]) * rep_mix_;
            }
            if (++loop_pos_ >= loop_len_) {        // new length or direction only at the seam
              loop_pos_ = 0;
              loop_rev_ = p.reverse;
              int want = rep_want;
              while (want > loop_max_ && want > 32) want /= 2;
              loop_len_ = want;
            }
          }
        }
        if (rep_ && !looping_) {
          rep_[2 * rep_w_] = Pack16(raw[0]);
          rep_[2 * rep_w_ + 1] = Pack16(raw[1]);
          if (++rep_w_ >= rep_frames_) rep_w_ = 0;
          if (filled_ < rep_frames_) ++filled_;
        }

        // ---- filter ----
        const float wet = wet_;
        float y[2];
        for (int c = 0; c < 2; ++c) {
          const float v0 = x[c];
          const float v3 = v0 - ic2_[c];
          const float v1 = a1 * ic1_[c] + a2 * v3;
          const float v2 = ic2_[c] + a2 * ic1_[c] + a3 * v3;
          ic1_[c] = 2.f * v1 - ic1_[c];
          ic2_[c] = 2.f * v2 - ic2_[c];
          const float filt = highpass_ ? (v0 - d * v1 - v2) : v2;
          y[c] = wet < 0.0001f ? v0 : v0 + (SoftKnee(filt) - v0) * wet;
        }

        // ---- dirt (after the filter, so the filter cannot strip it off again) ----
        if (grit > 0.f)
          for (int c = 0; c < 2; ++c) y[c] = Dirt(y[c], grit);

        // ---- dub echo (mono, added to both sides) ----
        if (echo_) {
          delay_ += (delay_t - delay_) * glide_;
          float pos = (float)echo_w_ - delay_;
          if (pos < 0.f) pos += (float)echo_len_;
          int a = (int)pos;
          const float frac = pos - (float)a;
          if (a >= echo_len_) a -= echo_len_;
          const int b = a + 1 >= echo_len_ ? 0 : a + 1;
          float e = Unpack16(echo_[a]) + (Unpack16(echo_[b]) - Unpack16(echo_[a])) * frac;

          hp_ += (e - hp_) * hp_c_;                // thin the lows of each repeat
          lp_ += ((e - hp_) - lp_) * lp_c_;        // and soften the highs
          const float back = lp_ * fb_ + (y[0] + y[1]) * 0.5f * send_;
          echo_[echo_w_] = Pack16(SoftKnee(back));
          if (++echo_w_ >= echo_len_) echo_w_ = 0;

          const float add = e * elevel_;
          // gentle limiting only while echoes are sounding
          knee_ += (fabsf(add) > 0.001f ? fast_ : -fast_ * 0.05f);
          knee_ = knee_ > 1.f ? 1.f : (knee_ < 0.f ? 0.f : knee_);
          for (int c = 0; c < 2; ++c) {
            y[c] += add;
            if (knee_ > 0.f) y[c] += (SoftKnee(y[c]) - y[c]) * knee_;
          }
        }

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
    }
  }

  // Meters: highest level since the last call to ClearMeters().
  volatile float in_peak = 0.f, out_peak = 0.f;
  volatile bool clipped = false;
  void ClearMeters() { in_peak = 0.f; out_peak = 0.f; }
  bool looping() const { return looping_; }

private:
  void Glide(float &v, float target) const {
    v += (target - v) * smooth_;
    if (fabsf(target - v) < 0.0005f) v = target;
  }

  float sr_ = 48000.f, smooth_ = 0.002f, fast_ = 0.005f, glide_ = 0.0002f;
  float hp_c_ = 0.02f, lp_c_ = 0.4f;
  float ic1_[2] = {0, 0}, ic2_[2] = {0, 0};
  float k_ = 0.f, r_ = 0.f, level_ = 1.f, wet_ = 0.f, on_ = 1.f;
  bool highpass_ = false;
  float drive_ = 0.f;

  int16_t *echo_ = nullptr, *rep_ = nullptr;
  int echo_len_ = 0, rep_frames_ = 0, echo_w_ = 0, rep_w_ = 0;
  float send_ = 0.f, elevel_ = 0.f, fb_ = 0.f, knee_ = 0.f, delay_ = 0.f, hp_ = 0.f, lp_ = 0.f;
  int filled_ = 0, loop_end_ = 0, loop_len_ = 0, loop_max_ = 0, loop_pos_ = 0;
  float rep_mix_ = 0.f;
  bool loop_rev_ = false;
  volatile bool looping_ = false;
};

} // namespace fx
