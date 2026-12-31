// Freakout FX - connects the plain C++ core to the Teensy audio system,
// and the switch that gives the main outputs to either Quadrants or FX.
#pragma once
#include <stdlib.h>
#include <string.h>
#include "../extern/f32/AudioStream_F32.h"
#include "FX_DSP.h"

#ifndef FX_HOST_TEST
extern "C" uint8_t external_psram_size;
#endif

namespace fx {

class AudioFx : public AudioStream_F32 {
public:
  AudioFx() : AudioStream_F32(2, queue_) { core.Init(AUDIO_SAMPLE_RATE_EXACT); }

  void update() override {
    audio_block_f32_t *in[2] = { receiveReadOnly_f32(0), receiveReadOnly_f32(1) };
    if (tail_ && !--tail_) active_ = false;       // stop using processor time once faded out
    if (active_) {
      audio_block_f32_t *out[2] = { allocate_f32(), allocate_f32() };
      if (out[0] && out[1]) {
        const int n = out[0]->length;
        for (int c = 0; c < 2; ++c) {
          if (in[c]) memcpy(out[c]->data, in[c]->data, n * sizeof(float));
          else memset(out[c]->data, 0, n * sizeof(float));   // silence still has to be processed
        }
        Live live;
        live.throwing = throwing_;
        live.repeating = repeating_;
        live.beat_s = beat_s_;
        core.Process(out[0]->data, out[1]->data, n, params, live);
        transmit(out[0], 0);
        transmit(out[1], 1);
      }
      for (int c = 0; c < 2; ++c) if (out[c]) release(out[c]);
    }
    for (int c = 0; c < 2; ++c) if (in[c]) release(in[c]);
  }

  // Called from the screen code. Each field is a single word or byte, so no lock is needed.
  void SetParams(const Params &p) { params = p; }
  // Called from the app's 60 us tick.
  void SetLive(bool throwing, bool repeating, float beat_s) {
    throwing_ = throwing;
    repeating_ = repeating;
    beat_s_ = beat_s;
  }
  bool has_memory() const { return echo_ && rep_; }
  bool has_reverb() const { return core.has_reverb(); }
  void SetActive(bool on) {
    if (on) {
      tail_ = 0;
      if (!active_) {
        Allocate();
        throwing_ = repeating_ = false;
        core.Reset();
        active_ = true;
      }
    } else if (active_) {
      tail_ = 8;                                  // run a few more blocks while the switch fades
    }
  }

  Core core;

  ~AudioFx() {
    if (echo_) extmem_free(echo_);
    if (rep_) extmem_free(rep_);
    if (rv_) free(rv_);
  }

private:
  // Taken on first use and kept. PSRAM if fitted (longer times), otherwise ordinary RAM. The reverb
  // (about 100 KB) reads its lines at random every sample, so it takes ordinary RAM (RAM2, fast):
  // there is room for it only when PSRAM holds the echo and the repeat.
  void Allocate() {
    if (tried_) return;
    tried_ = true;
    const float sr = AUDIO_SAMPLE_RATE_EXACT;
    const int echo_len = (int)(sr * (external_psram_size ? 2.0f : 0.75f));
    const int rep_frames = (int)(sr * (external_psram_size ? 2.0f : 0.52f));
    echo_ = static_cast<int16_t *>(extmem_malloc(echo_len * sizeof(int16_t)));
    rep_ = static_cast<int16_t *>(extmem_malloc(rep_frames * 2 * sizeof(int16_t)));
    core.SetBuffers(echo_, echo_len, rep_, rep_frames);
    if (external_psram_size) {
      const int rv_len = Plate::BufferSamples(sr);
      rv_ = static_cast<int16_t *>(malloc(rv_len * sizeof(int16_t)));
      core.SetReverb(rv_, rv_ ? rv_len : 0);
    }
  }

  Params params;
  int16_t *echo_ = nullptr, *rep_ = nullptr, *rv_ = nullptr;
  bool tried_ = false;
  volatile bool throwing_ = false, repeating_ = false;
  volatile float beat_s_ = 0.5f;
  volatile bool active_ = false;
  volatile uint8_t tail_ = 0;
  audio_block_f32_t *queue_[2];
};

// Inputs 0,1: Quadrants. Inputs 2,3: FX. Outputs 0,1: main L/R.
// Only one side is heard; changing over takes about 5 ms so there is no click.
class OutputSwitch : public AudioStream_F32 {
public:
  OutputSwitch() : AudioStream_F32(4, queue_) {
    step_ = 1.f / (0.005f * AUDIO_SAMPLE_RATE_EXACT);
  }

  void SelectFx(bool on) { target_ = on ? 1.f : 0.f; }

  void update() override {
    audio_block_f32_t *in[4];
    for (int i = 0; i < 4; ++i) in[i] = receiveReadOnly_f32(i);
    const float target = target_;
    const float start = mix_;
    float end = start;

    if (start == target) {                       // settled: pass blocks straight through
      const int side = target > 0.5f ? 2 : 0;
      for (int c = 0; c < 2; ++c) if (in[side + c]) transmit(in[side + c], c);
    } else {
      for (int c = 0; c < 2; ++c) {
        audio_block_f32_t *out = allocate_f32();
        if (!out) continue;
        float m = start;
        for (int i = 0; i < out->length; ++i) {
          if (m < target) { m += step_; if (m > target) m = target; }
          else if (m > target) { m -= step_; if (m < target) m = target; }
          const float a = in[c] ? in[c]->data[i] : 0.f;
          const float b = in[2 + c] ? in[2 + c]->data[i] : 0.f;
          out->data[i] = a + (b - a) * m;
        }
        end = m;
        transmit(out, c);
        release(out);
      }
      mix_ = end;
    }
    for (int i = 0; i < 4; ++i) if (in[i]) release(in[i]);
  }

private:
  float step_ = 0.004f;
  float mix_ = 0.f;
  volatile float target_ = 0.f;
  audio_block_f32_t *queue_[4];
};

} // namespace fx
