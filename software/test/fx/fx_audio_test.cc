// g++ -std=c++17 -O2 -Wall -fsanitize=address,undefined -include stub/fake_stream.h -I../../src fx_audio_test.cc -o t && ./t
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include "fx/FX_Audio.h"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { ++fails; printf("FAIL line %d: %s\n", __LINE__, msg); } } while (0)

static audio_block_f32_t *Block(float v) {
  auto *b = AudioStream_F32::allocate_f32();
  for (float &x : b->data) x = v;
  return b;
}
static void Drop(AudioStream_F32 &s) { for (auto *&b : s.out_) { AudioStream_F32::release(b); b = nullptr; } }

int main() {
  {
    fx::OutputSwitch sw;
    float prev = 0.2f, jump = 0;
    auto run = [&](float expect_end) {
      for (int n = 0; n < 6; ++n) {
        sw.in_[0] = Block(0.2f); sw.in_[1] = Block(0.2f); sw.in_[2] = Block(-0.6f); sw.in_[3] = Block(-0.6f);
        sw.update();
        CHECK(sw.out_[0] && sw.out_[1], "no output");
        for (float x : sw.out_[0]->data) { jump = fmaxf(jump, fabsf(x - prev)); prev = x; }
        Drop(sw);
      }
      CHECK(fabsf(prev - expect_end) < 1e-6f, "did not settle");
    };
    run(0.2f);                       // Quadrants
    sw.SelectFx(true);  run(-0.6f);  // FX
    sw.SelectFx(false); run(0.2f);   // back
    CHECK(jump < 0.005f, "click when changing over");
    printf("largest step while switching %.4f\n", jump);
    // silence on both sides must not crash or leak
    sw.update(); sw.SelectFx(true); sw.update(); Drop(sw);
  }
  {
    fx::AudioFx f;
    auto feed = [&] { f.in_[0] = Block(0.5f); f.in_[1] = Block(0.25f); f.update(); };
    feed(); CHECK(!f.out_[0], "inactive effect made output");
    f.SetActive(true); feed();
    CHECK(f.out_[0] && f.out_[0]->data[127] == 0.5f && f.out_[1]->data[127] == 0.5f, "default is not left on both outputs");
    Drop(f);
    fx::Params stereo; stereo.mono = false; f.SetParams(stereo); feed();
    CHECK(f.out_[0] && f.out_[0]->data[127] == 0.5f && f.out_[1]->data[127] == 0.25f, "stereo dry signal changed");
    Drop(f); f.update(); CHECK(f.out_[0] && f.out_[0]->data[0] == 0.f, "silent input not processed");
    Drop(f);
    f.SetActive(false);
    for (int i = 0; i < 7; ++i) { feed(); CHECK(f.out_[0] != nullptr, "stopped before the fade finished"); Drop(f); }
    feed(); CHECK(!f.out_[0], "did not stop after the fade");
  }
  CHECK(g_live_blocks == 0, "audio blocks leaked");
  printf(fails ? "%d FAILED\n" : "ALL PASSED\n", fails);
  return fails != 0;
}
