// v7.5: the left press no longer steps the lane pages (A does). The PLAY half is v8.0: the left turn
// picks the setting, the right knob picks the lane and a right press switches it to adjusting.
// g++ -std=c++17 -Istub -I.. v75_test.cc -o v75_test && ./v75_test
#include "HSApplication.h"
#define private public
#include "JansFreakout.h"
#undef private
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
typedef AppJansFreakout A;
static void Enc(A &a, bool left, int v) { UI::Event e{UI::EVENT_ENCODER, (uint16_t)(left ? OC::CONTROL_ENCODER_L : OC::CONTROL_ENCODER_R), v}; a.HandleEncoderEvent(e); }
static void Btn(A &a, int c) { UI::Event d{UI::EVENT_BUTTON_DOWN, (uint16_t)c, 0}, e{UI::EVENT_BUTTON_PRESS, (uint16_t)c, 0}; a.HandleButtonEvent(d); a.HandleButtonEvent(e); }
static void Hold(A &a, int c) { UI::Event e{UI::EVENT_BUTTON_LONG_PRESS, (uint16_t)c, 0}; a.HandleButtonEvent(e); }
static int Lit(int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) n += screen().px[y][x] == '#'; return n; }
static void Draw(A &a) { screen().clear(); screen().bad_chars = 0; a.DrawMenu(); }
int main() {
  // ---- lane pages: a short left press does nothing on any of them (v8.0: B steps the page list)
  { static A a; a.Init(); a.page = A::PAGE_LANE; a.lane_page = A::LP_SOUND; a.lane_sel = 4;   // DRUMS lane 5 is CV: four pages
    const int order[4] = { A::LP_SOUND, A::LP_PATTERN, A::LP_SCOPE, A::LP_MOD };            // the v8.0 order
    for (int k = 0; k < 4; ++k) {
      const int c = a.cursor; Btn(a, OC::CONTROL_BUTTON_L);
      CHECK(a.page == A::PAGE_LANE && a.lane_page == order[k] && a.cursor == c && a.engine.lane[4].mute == 0, "page %d: left press changes nothing", order[k]);
      Btn(a, OC::CONTROL_BUTTON_B); }
    CHECK(a.page == A::PAGE_GLOBAL, "B: SOUND, PATTERN, SCOPE, MOD, then GLOBAL");
    Btn(a, OC::CONTROL_BUTTON_L); CHECK(a.page == A::PAGE_GLOBAL, "left press does nothing on GLOBAL");
    Btn(a, OC::CONTROL_BUTTON_A); CHECK(a.page == A::PAGE_LANE && a.lane_page == A::LP_MOD, "A: back to MOD");
    Hold(a, OC::CONTROL_BUTTON_L); CHECK(a.engine.lane[4].mute == 1 && a.lane_page == A::LP_MOD, "hold left still mutes"); }
  // ---- PLAY (v8.0 knobs): left turn = setting; right knob picks the lane, press = adjust
  { static A a; a.Init(); a.engine.LoadKit(1);
    CHECK(a.page == A::PAGE_PLAY && !a.play_adj && a.play_set == A::PS_SEED, "v8.0: the app opens on PLAY, picking lanes, on Seed");
    Draw(a);
    CHECK(Lit(0, 54, 24, 62) < 60, "picking: the setting name is not inverted (%d px)", Lit(0, 54, 24, 62));
    CHECK(Lit(1, 11, 14, 18) > 60, "v8.0: the picked lane is inverted in the strip (%d px)", Lit(1, 11, 14, 18));
    Enc(a, true, 1); Enc(a, true, 1); CHECK(a.play_set == A::PS_DRIFT && a.lane_sel == 0, "left turn scrolls: Seed, Density, Drift; lane unchanged");
    for (int i = 0; i < 3; ++i) Enc(a, true, -1);
    CHECK(a.play_set == A::PS_FOCUS, "wraps back past Seed to Focus (the macros end the list)");
    Enc(a, true, -1); Enc(a, true, -1); CHECK(a.play_set == A::PS_CHAOS, "left turn back: Space, Chaos");
    for (int i = 0; i < 3; ++i) Enc(a, true, -1);
    CHECK(a.play_set == A::PS_OCTJ, "back x3: Energy, X drop, Octave jump");
    // ---- right turn picks the lane, values untouched
    const int oj0 = a.engine.lane[1].octj;
    Enc(a, false, 1); CHECK(a.lane_sel == 1 && a.play_set == A::PS_OCTJ && a.engine.lane[1].octj == oj0, "right turn picks lane 2, nothing changes");
    // ---- right press: adjust
    Btn(a, OC::CONTROL_BUTTON_R); CHECK(a.play_adj, "right press: adjusting");
    Draw(a);
    CHECK(Lit(0, 54, 66, 62) > 350, "adjusting: the name is inverted (%d px)", Lit(0, 54, 66, 62));
    CHECK(Lit(17, 11, 30, 18) > 60, "lane 2 still inverted in the strip (%d px)", Lit(17, 11, 30, 18));
    Enc(a, false, 5); CHECK(a.engine.lane[1].octj == oj0 + 5 && a.lane_sel == 1, "right turn edits Octave jump on lane 2");
    Enc(a, true, -1); CHECK(a.play_set == A::PS_REPEAT && a.play_adj && a.lane_sel == 1, "left turn: Repeat, still adjusting lane 2");
    const int rp = a.engine.lane[1].repeat; Enc(a, false, 1); CHECK(a.engine.lane[1].repeat == rp + 1, "and edits Repeat");
    Enc(a, true, -1); CHECK(a.play_set == A::PS_SLIDE && a.play_adj, "left turn back: Slide, still adjusting");
    // ---- press again: picking; on to ALL
    Btn(a, OC::CONTROL_BUTTON_R); CHECK(!a.play_adj, "press again: picking");
    for (int i = 0; i < 7; ++i) Enc(a, false, 1);
    CHECK(a.play_all, "right knob reaches ALL (lanes 3-8, then ALL)");
    Hold(a, OC::CONTROL_BUTTON_L); bool any = false; for (int i = 0; i < 8; ++i) any |= a.engine.lane[i].mute; CHECK(!any, "hold left on ALL mutes nothing");
    Draw(a); CHECK(Lit(1, 11, 126, 18) < 8 * 60, "no lane inverted on ALL");
    // ---- leaving PLAY resets the right knob to picking
    Btn(a, OC::CONTROL_BUTTON_R); { int n = 0; do { Btn(a, OC::CONTROL_BUTTON_B); ++n; } while (a.page != A::PAGE_PLAY && n < 10);
      CHECK(n == 6 && !a.play_adj && a.play_all, "B round 6 pages back to PLAY: picking again, ALL kept (%d)", n); }
    Btn(a, OC::CONTROL_BUTTON_R); Btn(a, OC::CONTROL_BUTTON_Y);
    CHECK(a.page == A::PAGE_PLAY && a.play_adj, "a short Y keeps the page and mode (still adjusting; v8.0: it drops the value)");
    Btn(a, OC::CONTROL_BUTTON_R);
    // ---- hold left mutes the selected lane in both modes
    a.play_all = false; a.lane_sel = 3; Hold(a, OC::CONTROL_BUTTON_L); CHECK(a.engine.lane[3].mute == 1, "hold left mutes while picking");
    Btn(a, OC::CONTROL_BUTTON_R); Hold(a, OC::CONTROL_BUTTON_L); CHECK(a.engine.lane[3].mute == 0 && a.play_adj, "and while adjusting");
    // ---- every setting draws in both modes with the firmware font
    int bad = 0; for (int m = 0; m < 2; ++m) for (int ps = 0; ps < A::PS_COUNT; ++ps) { a.play_adj = m; a.play_set = (int8_t)ps; Draw(a); bad += screen().bad_chars;
      CHECK(Lit(0, 54, 127, 62) > 0, "bottom row drawn"); }
    CHECK(bad == 0, "%d characters the font cannot draw", bad);
    // the inverted name never runs into the value
    a.play_adj = true; a.play_set = A::PS_PROB; a.lane_sel = 0; a.engine.lane[0].prob = 100; Draw(a);
    CHECK(Lit(68, 54, 99, 62) == 0, "'Probability' block and '100%%' leave a gap"); }
  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails != 0;
}
