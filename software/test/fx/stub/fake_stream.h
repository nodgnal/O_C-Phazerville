// Minimal stand-in for the Teensy float audio stream, for computer tests only.
#pragma once
#define _AudioStream_F32_h   // stops the real header being used
#include <stdint.h>
#define AUDIO_SAMPLE_RATE_EXACT 44100.0f
#define FX_HOST_TEST
#include <stdlib.h>
inline uint8_t external_psram_size = 0;
inline void *extmem_malloc(size_t n) { return malloc(n); }
inline void extmem_free(void *p) { free(p); }
struct audio_block_f32_t { float data[128]; int length = 128; int refs = 1; };
inline int g_live_blocks = 0;
class AudioStream_F32 {
public:
  AudioStream_F32(int, audio_block_f32_t **) {}
  virtual ~AudioStream_F32() {}
  virtual void update() = 0;
  audio_block_f32_t *in_[4] = {}, *out_[4] = {};
  static audio_block_f32_t *allocate_f32() { ++g_live_blocks; return new audio_block_f32_t(); }
  static void release(audio_block_f32_t *b) { if (b && !--b->refs) { delete b; --g_live_blocks; } }
  void transmit(audio_block_f32_t *b, int ch) { release(out_[ch]); ++b->refs; out_[ch] = b; }
  audio_block_f32_t *receiveReadOnly_f32(int i) { auto *b = in_[i]; in_[i] = nullptr; return b; }
};
