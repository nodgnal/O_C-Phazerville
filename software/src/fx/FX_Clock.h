// Freakout FX - works out the length of a beat from pulses on trigger 1,
// or from the Tempo setting when no pulses arrive. Plain C++.
#pragma once
#include <stdint.h>

namespace fx {

class Clock {
public:
  static constexpr float kTickHz = 16666.0f;        // app ISR rate (60 us)
  static constexpr uint32_t kTimeout = 33332;       // 2 s without a pulse: back to Tempo

  void Reset() { since_ = 0; period_ = 0.f; started_ = false; }

  // Call once per ISR tick; edge is true on the tick a pulse arrives.
  void Tick(bool edge) {
    if (started_ && since_ <= kTimeout) ++since_;
    if (since_ > kTimeout) { started_ = false; period_ = 0.f; since_ = 0; }
    if (!edge) return;
    if (started_ && since_ > 160) {                 // ignore anything under ~10 ms
      const float p = (float)since_;
      const float diff = p - period_;
      // small jitter is averaged out, a real tempo change is taken at once
      if (period_ > 0.f && diff < period_ * 0.02f && diff > -period_ * 0.02f) period_ += diff * 0.25f;
      else period_ = p;
    } else if (started_) {
      return;
    }
    started_ = true;
    since_ = 0;
  }

  bool external() const { return period_ > 0.f; }

  float BeatSeconds(int bpm, int ppqn) const {
    float s = external() ? period_ * (float)ppqn / kTickHz : 60.f / (float)bpm;
    if (s < 0.2f) s = 0.2f;                         // 300 BPM
    if (s > 1.5f) s = 1.5f;                         // 40 BPM
    return s;
  }

private:
  uint32_t since_ = 0;
  volatile float period_ = 0.f;
  bool started_ = false;
};

} // namespace fx
