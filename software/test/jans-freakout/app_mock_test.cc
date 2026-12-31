// Compiles the real JansFreakout.h against host stand-ins for the Phazerville API,
// then drives it: events, serialization round trip, screen render.
// g++ -std=c++17 -Wall -Wextra -Istub -I.. app_mock_test.cc -o app_mock_test
#include "HSApplication.h"
#define private public   // test-only: look inside the app
#include "JansFreakout.h"
#undef private
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void Dump(AppJansFreakout &app, const char *title) {
  screen().clear(); app.DrawMenu();
  printf("--- %s ---\n", title);
  for (int r = 0; r < 8; ++r) {
    for (int y = r * 8; y < r * 8 + 8; y += 2) {            // 4 text-ish rows per char row, pixels
      std::string line; for (int x = 0; x < 128; x += 1) line += screen().px[y][x]; (void)line; }
    printf("%s\n", screen().text[r].c_str());
  }
  // pixel view of the lane strip (y 11..27), 2 px per char horizontally
  for (int y = 11; y < 28; y += 2) { std::string l; for (int x = 0; x < 128; x += 2) l += (screen().px[y][x] == '#' || screen().px[y][x+1] == '#') ? '#' : '.'; printf("%s\n", l.c_str()); }
}
static void Enc(AppJansFreakout &a, bool left, int v) { UI::Event e{UI::EVENT_ENCODER, (uint16_t)(left ? OC::CONTROL_ENCODER_L : OC::CONTROL_ENCODER_R), v}; a.HandleEncoderEvent(e); }
static void Btn(AppJansFreakout &a, int c);
// B steps one flat page list (PLAY SOUND PATTERN [SCOPE] MOD GLOBAL); press B until `page` (and lane page `lp`).
// The CV settings sit under MOD (v8.4): a right press on the MOD page's row opens them.
static void To(AppJansFreakout &a, int page, int lp = -1) {
  if (page == AppJansFreakout::PAGE_CV) {
    if (a.page == page) return;
    To(a, AppJansFreakout::PAGE_LANE, AppJansFreakout::LP_MOD); Btn(a, OC::CONTROL_BUTTON_R);
  }
  for (int i = 0; i < 8 && !(a.page == page && (lp < 0 || a.lane_page == lp)); ++i) Btn(a, OC::CONTROL_BUTTON_B);
  CHECK(a.page == page && (lp < 0 || a.lane_page == lp), "could not reach page %d / lane page %d", page, lp); }
static void GoTo(AppJansFreakout &a, int param) {       // the lane page that holds `param`, then the cursor onto it
  int8_t list[AppJansFreakout::P_COUNT]; int n = 0, lp = -1;
  for (int p = 0; p < 2 && lp < 0; ++p) { n = a.BuildList(a.lane_sel, list, p); for (int k = 0; k < n; ++k) if (list[k] == param) lp = p; }
  if (lp >= 0) To(a, AppJansFreakout::PAGE_LANE, lp);
  n = a.BuildList(a.lane_sel, list);
  int want = -1; for (int k = 0; k < n; ++k) if (list[k] == param) want = k;
  for (int i = 0; i < 40 && want >= 0 && a.cursor != want; ++i) Enc(a, false, want > a.cursor ? 1 : -1);
  CHECK(a.CurrentParam() == param, "could not reach param %d", param);
}
static void Btn(AppJansFreakout &a, int c) { UI::Event e{UI::EVENT_BUTTON_PRESS, (uint16_t)c, 0}; a.HandleButtonEvent(e); }
static void Press(AppJansFreakout &a, int c) {          // a real press: down, then release
  UI::Event d{UI::EVENT_BUTTON_DOWN, (uint16_t)c, 0}, u{UI::EVENT_BUTTON_RELEASE, (uint16_t)c, 0};
  a.HandleButtonEvent(d); a.HandleButtonEvent(u); }
static void Zp(AppJansFreakout &a) { Press(a, OC::CONTROL_BUTTON_Z); }
static void Hold(AppJansFreakout &a, int c) { UI::Event e{UI::EVENT_BUTTON_LONG_PRESS, (uint16_t)c, 0}; a.HandleButtonEvent(e); }

int main() {
  static AppJansFreakout app;
  app.Init();
  OC::IOFrame f;
  // ---- starts stopped; Z (lightning bolt) runs and stops, UP too (v6.7) ----------------------
  CHECK(!app.engine.running, "the app should start stopped");
  for (int k = 0; k < 5000; ++k) app.Process(&f);
  CHECK(app.engine.beat == 0 && app.engine.frac == 0, "nothing may move before a start");
  { UI::Event d{UI::EVENT_BUTTON_DOWN, (uint16_t)OC::CONTROL_BUTTON_Z, 0}, u{UI::EVENT_BUTTON_RELEASE, (uint16_t)OC::CONTROL_BUTTON_Z, 0};
    UI::Event lu{UI::EVENT_BUTTON_LONG_RELEASE, (uint16_t)OC::CONTROL_BUTTON_Z, 0};
    UI::Event ld{UI::EVENT_BUTTON_LONG_PRESS, (uint16_t)OC::CONTROL_BUTTON_Z, 0};
    UI::Event e{UI::EVENT_ENCODER, (uint16_t)OC::CONTROL_ENCODER_R, 1};
    UI::Event ldn{UI::EVENT_BUTTON_DOWN, (uint16_t)OC::CONTROL_BUTTON_L, 0};
    app.HandleButtonEvent(d); CHECK(!app.engine.running, "Z acts on release, not on press");
    app.HandleButtonEvent(u); CHECK(app.engine.running, "Z release starts");
    app.HandleButtonEvent(d); app.HandleButtonEvent(ld); app.HandleButtonEvent(lu);
    CHECK(!app.engine.running, "a long Z press stops too");
    for (int k = 0; k < 50; ++k) app.Process(&f);
    CHECK(app.engine.beat == 0 && app.engine.frac == 0, "Z stop rewinds");
    // Z held while turning an encoder or pressing another button = a chord: no run/stop
    app.HandleButtonEvent(d); app.HandleEncoderEvent(e); app.HandleButtonEvent(u);
    CHECK(!app.engine.running, "Z + encoder turn must not start");
    app.HandleButtonEvent(d); app.HandleButtonEvent(ldn); app.HandleButtonEvent(u);
    CHECK(!app.engine.running, "Z + left button must not start");
    // Z down, then the firmware opens a menu (the app gets an app event), Z release lands later
    app.HandleButtonEvent(d); app.HandleAppEvent(OC::APP_EVENT_SUSPEND); app.HandleButtonEvent(u);
    CHECK(!app.engine.running, "Z release after a menu must not start");
    // a release with no press before it (press went to a menu) does nothing
    app.HandleButtonEvent(u); CHECK(!app.engine.running, "lone Z release ignored");
    // A no longer runs or stops (v6.8: it restarts)
    Press(app, OC::CONTROL_BUTTON_A); CHECK(!app.engine.running, "A must not start");
    app.HandleButtonEvent(d); app.HandleButtonEvent(u); CHECK(app.engine.running, "Z starts again"); }
  // external clock while stopped does not move the lanes; a start then begins on the next pulse at step 1
  { static AppJansFreakout x; x.Init(); OC::IOFrame g; x.engine.ext_sync = true; x.engine.ext_ppqn = 1;
    for (int p = 0; p < 6; ++p) { g.clock[0] = true; x.Process(&g); g.clock[0] = false; for (int k = 0; k < 999; ++k) x.Process(&g); }
    CHECK(x.engine.beat == 0 && x.engine.frac == 0, "EXT pulses moved a stopped app (beat %u)", x.engine.beat);
    Zp(x);
    for (int p = 0; p < 3; ++p) { g.clock[0] = true; x.Process(&g); g.clock[0] = false; for (int k = 0; k < 999; ++k) x.Process(&g); }
    CHECK(x.engine.beat == 2, "after start, 3 pulses = beat 2 (got %u)", x.engine.beat);
    Zp(x); for (int k = 0; k < 10; ++k) x.Process(&g);
    Zp(x);
    g.clock[0] = true; x.Process(&g); g.clock[0] = false;
    CHECK(x.engine.beat == 0 && x.engine.frac < 0x10000000u, "restart on EXT lands on step 1 (beat %u frac %u)", x.engine.beat, x.engine.frac); }
  CHECK(app.appdata_storage_size() == 953, "storage %zu", app.appdata_storage_size());

  // run 2 s of ticks, outputs must move and stay in range
  int mn = 0, mx = 0;
  for (int t = 0; t < 33333; ++t) { app.Process(&f); for (int c = 0; c < 8; ++c) { mn = std::min(mn, app.outputs_[c]); mx = std::max(mx, app.outputs_[c]); } }
  CHECK(mx > 7000 && mx <= 15360 && mn >= -15360, "range %d..%d", mn, mx);
  Dump(app, "lane 1 selected");

  // navigate: pick lane 5 (sine), move cursor to PROB, edit it, edit euclid preset
  To(app, AppJansFreakout::PAGE_LANE, AppJansFreakout::LP_SOUND);   // v8.0: the app opens on PLAY; B = SOUND
  for (int i = 0; i < 8 && app.lane_sel > 0; ++i) Enc(app, true, -1);   // the Z-chord turn above picked lane 2 on PLAY
  for (int i = 0; i < 4; ++i) Enc(app, true, 1);
  CHECK(app.lane_sel == 4, "left knob on a lane page: lane 5 (%d)", app.lane_sel);
  GoTo(app, AppJansFreakout::P_PROB);
  Btn(app, OC::CONTROL_BUTTON_R); Enc(app, false, -25); Btn(app, OC::CONTROL_BUTTON_R);
  CHECK(app.engine.lane[4].prob == 75, "PB edit gave %d", app.engine.lane[4].prob);
  Dump(app, "lane 5, PB edited");
  GoTo(app, AppJansFreakout::P_EUCLID);
  Btn(app, OC::CONTROL_BUTTON_R); Enc(app, false, 1); Enc(app, false, 1); Btn(app, OC::CONTROL_BUTTON_R);

  // mute lane 1 from the left encoder button, stop/run
  Hold(app, OC::CONTROL_BUTTON_L);                  // hold left: mute
  Zp(app);
  for (int t = 0; t < 100; ++t) app.Process(&f);
  for (int c = 0; c < 8; ++c) CHECK(app.outputs_[c] == app.engine.lane[c].offset * 15360 / 100, "stopped lane %d not at rest: %d", c, app.outputs_[c]);
  Zp(app);
  CHECK(app.engine.running, "run toggled back on");

  // CV and global pages (v8.0: B from PATTERN -> [SCOPE] -> MOD -> CV -> GLOBAL)
  To(app, AppJansFreakout::PAGE_CV); Dump(app, "CV page, nothing assigned");
  Btn(app, OC::CONTROL_BUTTON_DOWN); CHECK(app.page == AppJansFreakout::PAGE_GLOBAL, "B after CV should show the global page");
  Btn(app, OC::CONTROL_BUTTON_R); Enc(app, false, 5); Btn(app, OC::CONTROL_BUTTON_R);   // BPM +5
  Dump(app, "global page");

  // save, wipe, restore: round trip identical
  uint8_t buf[1024]; memset(buf, 0, sizeof buf);
  util::StreamBufferWriter w(buf, sizeof buf);
  size_t n = app.SaveAppData(w);
  CHECK(n == 953 && !w.overflow(), "wrote %zu bytes", n);
  static AppJansFreakout app2; app2.Init(); app2.engine.running = true;
  util::StreamBufferReader r(buf, n);
  size_t m = app2.RestoreAppData(r);
  CHECK(m == n, "read %zu of %zu", m, n);
  uint8_t buf2[1024]; memset(buf2, 0, sizeof buf2); util::StreamBufferWriter w2(buf2, sizeof buf2);
  app2.SaveAppData(w2);
  CHECK(memcmp(buf, buf2, n) == 0, "round trip differs");

  // blank EEPROM (all zeros) and garbage must not crash or leave illegal values
  { uint8_t zeros[1024]; memset(zeros, 0, sizeof zeros); static AppJansFreakout a3; a3.Init(); a3.engine.running = true;
    util::StreamBufferReader rz(zeros, sizeof zeros); a3.RestoreAppData(rz);
    for (int t = 0; t < 1000; ++t) a3.Process(&f); }
  { srand(7); for (int k = 0; k < 200; ++k) { uint8_t g[1024]; for (auto &b : g) b = (uint8_t)rand(); g[0] = (uint8_t)(2 + (k & 1));
      static AppJansFreakout a4; a4.Init(); a4.engine.running = true; util::StreamBufferReader rg(g, sizeof g); a4.RestoreAppData(rg);
      for (int t = 0; t < 2000; ++t) { a4.Process(&f); for (int c = 0; c < 8; ++c) CHECK(a4.outputs_[c] >= -15360 && a4.outputs_[c] <= 15360, "garbage out of range"); }
      screen().clear(); a4.DrawMenu(); } }

  // external clock + reset inputs through the real Controller()
  { static AppJansFreakout a5; a5.Init(); a5.engine.running = true; OC::IOFrame g;
    To(a5, AppJansFreakout::PAGE_GLOBAL);   // global page, cursor on BPM
    Enc(a5, true, 1); Enc(a5, true, 1);               // cursor -> SWING -> SYNC (v8.3)
    Btn(a5, OC::CONTROL_BUTTON_R); Enc(a5, false, 1); Btn(a5, OC::CONTROL_BUTTON_R);
    CHECK(a5.engine.ext_sync && a5.engine.ext_ppqn == 4, "SYNC did not go EXT (4 a beat), ppqn %d", a5.engine.ext_ppqn);
    for (int t = 0; t < 5000; ++t) a5.Process(&g);    // no pulses yet: nothing may move
    CHECK(a5.engine.beat == 0 && a5.engine.frac == 0, "moved without clock");
    for (int p = 0; p < 33; ++p) {                    // 33 pulses, 1000 ticks apart
      g.clock[0] = true; a5.Process(&g); g.clock[0] = false;
      for (int t = 0; t < 999; ++t) a5.Process(&g);
    }
    double pos = a5.engine.beat + a5.engine.frac / 4294967296.0;
    CHECK(pos > 7.9 && pos < 8.3, "ext position %f (want about 8 beats)", pos);
    g.clock[1] = true; g.clock[0] = true; a5.Process(&g); g.clock[1] = g.clock[0] = false;
    CHECK(a5.engine.beat == 0 && a5.engine.frac == a5.engine.ext_inc_, "reset+clock: pulse lands on 0, then one tick of motion; got %u/%u", a5.engine.beat, a5.engine.frac);
    OC::IOConfig cfg; a5.GetIOConfig(cfg); CHECK(!strcmp(cfg.outputs[7].label, "Lane 8"), "io label %s", cfg.outputs[7].label);
    CHECK(!strcmp(cfg.digital_inputs[1].label, "Reset"), "io label %s", cfg.digital_inputs[1].label); }

  // ---- lane types, kits, scales (new in v2) -------------------------------------------
  { static AppJansFreakout a6; a6.Init(); a6.engine.running = true; OC::IOFrame g;
    // lane types from Init (kit DRUMS): 4 trig, 4 cv
    CHECK(a6.engine.lane[0].type == jf::TYPE_TRIG && a6.engine.lane[7].type == jf::TYPE_CV, "drums kit types");
    // a TRIG lane shows no scale or shape rows, a CV lane shows no TRIG length
    { int8_t list[AppJansFreakout::P_COUNT]; int n = a6.BuildAll(0, list); bool shape = false, scale = false, tl = false;
      for (int k = 0; k < n; ++k) { shape |= list[k] == AppJansFreakout::P_SHAPE; scale |= list[k] == AppJansFreakout::P_SCALE; tl |= list[k] == AppJansFreakout::P_WIDTH; }
      CHECK(!shape && !scale && tl, "TRIG lane rows wrong"); }

    // global page: KIT 2 (ACID), LOAD
    To(a6, AppJansFreakout::PAGE_GLOBAL);
    Enc(a6, true, 1); Enc(a6, true, 1); Enc(a6, true, 1);          // cursor -> KIT
    Enc(a6, false, 1);                                              // v8.3: the KIT row picks at once
    CHECK(a6.kit_sel == 1, "kit_sel %d", a6.kit_sel);
    Btn(a6, OC::CONTROL_BUTTON_R); CHECK(a6.engine.lane[0].type == jf::TYPE_TRIG && a6.g_ask == AppJansFreakout::G_KIT, "v8.3: KIT asks first");
    Btn(a6, OC::CONTROL_BUTTON_R);
    Dump(a6, "global page, kit 2 loaded");
    CHECK(a6.engine.lane[0].type == jf::TYPE_GATE && a6.engine.lane[0].src == jf::SRC_3PO, "acid gate lane");
    CHECK(a6.engine.lane[1].shape == jf::SHAPE_PITCH && a6.engine.lane[1].follow == 1, "acid pitch lane");
    CHECK(HS::mock_scale[1] == OC::Scales::SCALE_SEMI + 6, "scale %d was not sent to quantizer 2", HS::mock_scale[1]);
    To(a6, AppJansFreakout::PAGE_LANE, AppJansFreakout::LP_SOUND);  // round to the lane pages

    // pitch lane output is always a note of its scale (when not mid-slide)
    int checked = 0, bad = 0;
    for (int t = 0; t < 200000; ++t) {
      a6.Process(&g);
      const jf::LaneState &s = a6.engine.st[1];
      if ((s.pitch_cur >> 8) == s.pitch_target && t > 3000) {
        ++checked;
        bool ok = false;
        for (int d = -10; d <= 40 && !ok; ++d) if (HS::QuantizerLookup(1, 64 + d) == a6.outputs_[1]) ok = true;
        if (!ok) ++bad;
      }
    }
    CHECK(checked > 100000 && bad == 0, "pitch lane: %d of %d samples off the scale", bad, checked);

    // pick lane 2 on screen, and change its scale and root with the encoders
    Enc(a6, true, 1);
    GoTo(a6, AppJansFreakout::P_SCALE);
    Dump(a6, "lane 2 (pitch) selected, cursor on SC");
    Btn(a6, OC::CONTROL_BUTTON_R); Enc(a6, false, 1); Btn(a6, OC::CONTROL_BUTTON_R);
    CHECK(a6.engine.lane[1].scale == OC::Scales::SCALE_SEMI + 7 && HS::mock_scale[1] == OC::Scales::SCALE_SEMI + 7, "scale edit");
    GoTo(a6, AppJansFreakout::P_ROOT);
    Btn(a6, OC::CONTROL_BUTTON_R); Enc(a6, false, 1); Enc(a6, false, 1); Btn(a6, OC::CONTROL_BUTTON_R);
    CHECK(a6.engine.lane[1].root == 2 && HS::mock_root[1] == 2, "root edit");

    // change a lane's type from the screen: lane 8 CV -> GATE
    for (int i = 0; i < 6; ++i) Enc(a6, true, 1);
    GoTo(a6, AppJansFreakout::P_TYPE);
    Btn(a6, OC::CONTROL_BUTTON_R); Enc(a6, false, -1); Btn(a6, OC::CONTROL_BUTTON_R);
    CHECK(a6.engine.lane[7].type == jf::TYPE_GATE && a6.engine.lane[7].width == 50 && a6.engine.lane[7].level == 30, "type edit to GATE");
    Dump(a6, "lane 8 turned into a GATE");

    // follow: lane 8 follows lane 1 (never itself)
    GoTo(a6, AppJansFreakout::P_FOLLOW);
    Btn(a6, OC::CONTROL_BUTTON_R); Enc(a6, false, 1); Btn(a6, OC::CONTROL_BUTTON_R);
    CHECK(a6.engine.lane[7].follow == 1 && a6.engine.LeaderOf(7) == 0, "follow edit");
    { int8_t list[AppJansFreakout::P_COUNT]; int n = a6.BuildAll(7, list); bool ratio = false;
      for (int k = 0; k < n; ++k) ratio |= list[k] == AppJansFreakout::P_RATIO;
      CHECK(!ratio, "a follower should not show RT"); }
    for (int t = 0; t < 20000; ++t) a6.Process(&g);

    // save the whole thing, restore into a fresh app: identical bytes, scales re-sent
    uint8_t b1[1024]; memset(b1, 0, sizeof b1); util::StreamBufferWriter wa(b1, sizeof b1);
    size_t na = a6.SaveAppData(wa);
    CHECK(na == 953, "acid save size %zu", na);
    HS::mock_scale[1] = 0; HS::mock_root[1] = 0;
    static AppJansFreakout a7; a7.Init(); a7.engine.running = true;
    util::StreamBufferReader ra(b1, na); a7.RestoreAppData(ra);
    uint8_t b2[1024]; memset(b2, 0, sizeof b2); util::StreamBufferWriter wb(b2, sizeof b2); a7.SaveAppData(wb);
    CHECK(memcmp(b1, b2, na) == 0, "acid round trip differs");
    CHECK(HS::mock_scale[1] == OC::Scales::SCALE_SEMI + 7 && HS::mock_root[1] == 2, "restore did not re-send the scale (%d, %d)", HS::mock_scale[1], HS::mock_root[1]);
    CHECK(a7.engine.lane[7].follow == 1 && a7.engine.lane[7].type == jf::TYPE_GATE, "restored follow/type");

    // old version-1 data is ignored, not misread
    { uint8_t old[1024]; memset(old, 0xAA, sizeof old); old[0] = 1; static AppJansFreakout a8; a8.Init(); a8.engine.running = true;
      util::StreamBufferReader ro(old, sizeof old); a8.RestoreAppData(ro);
      CHECK(a8.engine.lane[0].type == jf::TYPE_TRIG, "v1 data should leave the defaults"); }
  }

  // ---- CV page (new in v3) --------------------------------------------------------------
  { static AppJansFreakout a9; a9.Init(); a9.engine.running = true; OC::IOFrame g;
    memset(HS::mock_cv, 0, sizeof HS::mock_cv);
    To(a9, AppJansFreakout::PAGE_CV);                                                                 // CV page
    // input 3 -> lane 5, DENSITY... pick LEVEL: lane 5 is a sine at 100 %, so use lane 1 (TRIG, level 50)
    Enc(a9, true, 1); Enc(a9, true, 1);                             // input 3
    CHECK(a9.cv_sel == 2, "cv_sel %d", a9.cv_sel);
    Enc(a9, false, 1);                                              // cursor SR -> TG
    CHECK(a9.engine.mod[2].target == 1 && a9.engine.mod[0].target == 0, "a free input shows up aimed at lane 1, input 1 free again (%d %d)", a9.engine.mod[2].target, a9.engine.mod[0].target);
    Enc(a9, false, 1);                                              // cursor -> PM
    Btn(a9, OC::CONTROL_BUTTON_R);
    for (int i = 0; i < jf::JM_LEVEL; ++i) Enc(a9, false, 1);      // DN -> ... -> LV
    Btn(a9, OC::CONTROL_BUTTON_R);
    CHECK(a9.engine.mod[2].param == jf::JM_LEVEL, "param %d", a9.engine.mod[2].param);
    Enc(a9, false, 1);                                              // cursor -> AT
    Btn(a9, OC::CONTROL_BUTTON_R); Enc(a9, false, -10); Btn(a9, OC::CONTROL_BUTTON_R);        // 100 % -> 50 %
    CHECK(a9.engine.mod[2].atten == 10, "atten %d (units of 5%%), wanted 10", a9.engine.mod[2].atten);
    Enc(a9, false, 1);                                              // cursor -> OS
    Btn(a9, OC::CONTROL_BUTTON_R); Enc(a9, false, 4); Btn(a9, OC::CONTROL_BUTTON_R);          // +20 %
    CHECK(a9.engine.mod[2].offset == 4, "offset %d, wanted 4", a9.engine.mod[2].offset);
    Dump(a9, "CV page: input 3 -> L1 LV, 50% atten, +20% offset");

    // no cable: u = 0.2 -> LV 50 + 0.2*200 = 90
    for (int t = 0; t < 2000; ++t) a9.Process(&g);
    CHECK(a9.engine.eff[0].level == 90, "no cable, offset only: level %d, wanted 90", a9.engine.eff[0].level);
    // +5 V on the input: u = 0.5 + 0.2 = 0.7 -> 50 + 140 -> clamped 100
    HS::mock_cv[2] = 5 * 1536;
    for (int t = 0; t < 2000; ++t) a9.Process(&g);
    CHECK(a9.engine.eff[0].level == 100, "+5 V: level %d, wanted 100", a9.engine.eff[0].level);
    // -2.5 V: u = -0.25 + 0.2 = -0.05 -> 50 - 10 = 40
    HS::mock_cv[2] = -(int)(2.5 * 1536);
    for (int t = 0; t < 2000; ++t) a9.Process(&g);
    CHECK(a9.engine.eff[0].level == 40, "-2.5 V: level %d, wanted 40", a9.engine.eff[0].level);
    CHECK(a9.engine.lane[0].level == 50, "knob value changed to %d", a9.engine.lane[0].level);
    Dump(a9, "CV page with -2.5 V on input 3");

    // lane page shows the live value with *
    Btn(a9, OC::CONTROL_BUTTON_DOWN); Btn(a9, OC::CONTROL_BUTTON_DOWN); Btn(a9, OC::CONTROL_BUTTON_DOWN);   // GLOBAL, PLAY, SOUND
    CHECK(a9.page == AppJansFreakout::PAGE_LANE, "should be back on the lane page");
    GoTo(a9, AppJansFreakout::P_LEVEL);
    screen().clear(); a9.DrawMenu();
    bool tilde = false; for (auto &row : screen().text) if (row.find("*40") != std::string::npos) tilde = true;
    CHECK(tilde, "lane page should show 'LV *40' for a modulated level");
    Dump(a9, "lane 1, level moved by CV");

    // save and restore the slot
    uint8_t b1[1024]; memset(b1, 0, sizeof b1); util::StreamBufferWriter wa(b1, sizeof b1);
    size_t na = a9.SaveAppData(wa);
    CHECK(na == 953, "v3 save size %zu", na);
    static AppJansFreakout a10; a10.Init(); a10.engine.running = true;
    util::StreamBufferReader ra(b1, na); a10.RestoreAppData(ra);
    CHECK(a10.engine.mod[2].target == 1 && a10.engine.mod[2].param == jf::JM_LEVEL &&
          a10.engine.mod[2].atten == 10 && a10.engine.mod[2].offset == 4, "slot did not round trip");
    uint8_t b2[1024]; memset(b2, 0, sizeof b2); util::StreamBufferWriter wb(b2, sizeof b2); a10.SaveAppData(wb);
    CHECK(memcmp(b1, b2, na) == 0, "v3 round trip differs");

    // older saves still load: v3 = 27-byte lanes + CV slots, v2 = 27-byte lanes only
    { uint8_t v3[1024]; size_t o = 0; memcpy(v3, b1, 5); o = 5;
      for (int i = 0; i < 8; ++i) { memcpy(v3 + o, b1 + 5 + i * 45, 27); o += 27; }
      memcpy(v3 + o, b1 + 5 + 8 * 45, 32); o += 32; v3[0] = 3;
      // v4 = 29-byte lanes (drift, lock) + slots
      { uint8_t v4[1024]; size_t q = 5; memcpy(v4, b1, 5); v4[0] = 4;
        for (int i = 0; i < 8; ++i) { memcpy(v4 + q, b1 + 5 + i * 45, 29); q += 29; }
        memcpy(v4 + q, b1 + 5 + 8 * 45, 32); q += 32;
        static AppJansFreakout a16; a16.Init(); a16.engine.running = true; util::StreamBufferReader r4(v4, q); size_t u4 = a16.RestoreAppData(r4);
        { uint8_t v5[1024]; size_t q5 = 5; memcpy(v5, b1, 5); v5[0] = 5;
          for (int i = 0; i < 8; ++i) { memcpy(v5 + q5, b1 + 5 + i * 45, 38); q5 += 38; }
          memcpy(v5 + q5, b1 + 5 + 8 * 45, 32); q5 += 32;
          static AppJansFreakout a17; a17.Init(); a17.engine.running = true; util::StreamBufferReader r5(v5, q5); size_t u5 = a17.RestoreAppData(r5);
          CHECK(u5 == 341 && a17.engine.lane[1].bias == 0 && a17.engine.mod[2].atten == 10, "v5 data: used %zu", u5); }
        { uint8_t v6[1024]; size_t q6 = 5; memcpy(v6, b1, 5); v6[0] = 6;          // v6 = 41-byte lanes (no X drop)
          for (int i = 0; i < 8; ++i) { memcpy(v6 + q6, b1 + 5 + i * 45, 41); q6 += 41; }
          memcpy(v6 + q6, b1 + 5 + 8 * 45, 32); q6 += 32;
          static AppJansFreakout a18; a18.Init(); a18.engine.lane[3].xdrop = 1;
          util::StreamBufferReader r6(v6, q6); size_t u6 = a18.RestoreAppData(r6);
          CHECK(u6 == 365 && a18.engine.lane[3].xdrop == 0 && a18.engine.mod[2].atten == 10, "v6 data: used %zu", u6); }
        { uint8_t v7[440]; size_t q7 = 5; memcpy(v7, b1, 5); v7[0] = 7;          // v7 = 43-byte lanes (no A / D)
          for (int i = 0; i < 8; ++i) { memcpy(v7 + q7, b1 + 5 + i * 45, 43); q7 += 43; }
          memcpy(v7 + q7, b1 + 5 + 8 * 45, 32); q7 += 32;
          static AppJansFreakout a19; a19.Init(); a19.engine.lane[4].att = 9;
          util::StreamBufferReader r7(v7, q7); size_t u7 = a19.RestoreAppData(r7);
          CHECK(u7 == 381 && a19.engine.lane[4].att == 50 && a19.engine.lane[4].dec == 50 && a19.engine.mod[2].atten == 10, "v7 data: used %zu", u7); }
        CHECK(u4 == 269 && a16.engine.mod[2].atten == 10 && a16.engine.lane[0].bank == 0 && a16.engine.lane[0].seed == a10.engine.lane[0].seed, "v4 data: used %zu", u4); }
      static AppJansFreakout a13; a13.Init(); a13.engine.running = true;
      util::StreamBufferReader r3(v3, o); size_t used3 = a13.RestoreAppData(r3);
      CHECK(used3 == 253 && a13.engine.mod[2].atten == 10 && a13.engine.lane[0].drift == 0 && a13.engine.lane[0].lock == 0, "v3 data: used %zu", used3);
      uint8_t v2[1024]; memcpy(v2, v3, 221); v2[0] = 2; static AppJansFreakout a11; a11.Init(); a11.engine.running = true;
      a11.engine.mod[2].target = 5;
      util::StreamBufferReader r2(v2, 221); size_t used = a11.RestoreAppData(r2);
      CHECK(used == 221 && a11.engine.mod[2].target == 0, "v2 data: used %zu, slot target %d", used, a11.engine.mod[2].target);
      CHECK(a11.engine.lane[0].type == a10.engine.lane[0].type && a11.engine.lane[7].ratio == a10.engine.lane[7].ratio, "v2 lanes restored"); }

    // garbage in the slot bytes is clamped
    { uint8_t gb[1024]; memcpy(gb, b1, 408); for (int i = 365; i < 408; ++i) gb[i] = 0xFF; static AppJansFreakout a12; a12.Init(); a12.engine.running = true;
      util::StreamBufferReader rg(gb, 408); a12.RestoreAppData(rg);
      for (int i = 0; i < 8; ++i) {
        const jf::ModSlot &m = a12.engine.mod[i];
        CHECK(m.target <= jf::kModTargetAll && m.param < jf::JM_COUNT && m.atten >= -40 && m.atten <= 40 && m.offset >= -20 && m.offset <= 20, "slot %d not clamped", i); }
      for (int t = 0; t < 4000; ++t) { a12.Process(&g); for (int c = 0; c < 8; ++c) CHECK(a12.outputs_[c] >= -15360 && a12.outputs_[c] <= 15360, "garbage slot out of range"); } }

    OC::IOConfig cfg; a9.GetIOConfig(cfg); CHECK(!strcmp(cfg.cv[2].label, "Mod 3"), "cv label %s", cfg.cv[2].label);
    memset(HS::mock_cv, 0, sizeof HS::mock_cv);
  }

  // ---- DRIFT, LOCK and the pattern view (v4) ---------------------------------------------
  { static AppJansFreakout a14; a14.Init(); a14.engine.running = true; OC::IOFrame g;
    // acid kit: lane 1 is a 3PO gate
    To(a14, AppJansFreakout::PAGE_GLOBAL);          // global
    Enc(a14, true, 1); Enc(a14, true, 1); Enc(a14, true, 1);
    Enc(a14, false, 1); Btn(a14, OC::CONTROL_BUTTON_R); Btn(a14, OC::CONTROL_BUTTON_R);   // v8.3: KIT turns to ACID, two presses load
    To(a14, AppJansFreakout::PAGE_LANE, AppJansFreakout::LP_SOUND);                 // lane page
    CHECK(a14.page == AppJansFreakout::PAGE_LANE, "back on the lane page");
    for (int t = 0; t < 4000; ++t) a14.Process(&g);
    GoTo(a14, AppJansFreakout::P_DRIFT);
    Btn(a14, OC::CONTROL_BUTTON_R); Enc(a14, false, 30); Btn(a14, OC::CONTROL_BUTTON_R);
    CHECK(a14.engine.lane[0].drift == 30, "drift %d", a14.engine.lane[0].drift);
    GoTo(a14, AppJansFreakout::P_LOCK);
    Btn(a14, OC::CONTROL_BUTTON_R);                                                 // one press toggles
    CHECK(a14.engine.lane[0].lock == 1 && !a14.isEditing, "lock should toggle at once");
    Dump(a14, "lane 1: pattern view, LK ON, DR 30");
    // pattern view: some blocks drawn between y 20 and 28, and a playhead on y 28
    int on = 0; for (int y = 20; y < 28; ++y) for (int x = 0; x < 128; ++x) if (screen().px[y][x] == '#') ++on;
    int head = 0; for (int x = 0; x < 128; ++x) if (screen().px[28][x] == '#') ++head;
    CHECK(on > 20 && head >= 4, "pattern view looks empty: %d px, playhead %d", on, head);
    // an euclid lane has no DR row, but has LK
    for (int i = 0; i < 2; ++i) Enc(a14, true, 1);
    { int8_t list[AppJansFreakout::P_COUNT]; int n = a14.BuildAll(2, list); bool dr = false, lk = false;
      for (int k = 0; k < n; ++k) { dr |= list[k] == AppJansFreakout::P_DRIFT; lk |= list[k] == AppJansFreakout::P_LOCK; }
      CHECK(!dr && lk, "euclid lane rows: DR %d LK %d", dr, lk); }
    { int8_t list[AppJansFreakout::P_COUNT]; int n = a14.BuildAll(1, list); bool lk = false;
      for (int k = 0; k < n; ++k) lk |= list[k] == AppJansFreakout::P_LOCK;
      CHECK(!lk, "a follower should not show LK"); }
    // save / restore keeps drift and lock
    uint8_t b[1024]; memset(b, 0, sizeof b); util::StreamBufferWriter w(b, sizeof b); size_t n = a14.SaveAppData(w);
    static AppJansFreakout a15; a15.Init(); a15.engine.running = true; util::StreamBufferReader r(b, n); a15.RestoreAppData(r);
    CHECK(a15.engine.lane[0].drift == 30 && a15.engine.lane[0].lock == 1, "drift/lock not restored");
    // every lane page of every lane renders without drawing outside the screen (stub bounds-checks)
    for (int l = 0; l < 8; ++l) { a15.lane_sel = l; screen().clear(); a15.DrawMenu(); }
  }

  // ---- SEED BANK (v5) ---------------------------------------------------------------------
  { static AppJansFreakout b1a; b1a.Init(); b1a.engine.running = true; OC::IOFrame g;
    const uint16_t sA = b1a.engine.lane[0].seed, sB = b1a.engine.lane[0].seeds[1];
    GoTo(b1a, AppJansFreakout::P_BANK);
    Btn(b1a, OC::CONTROL_BUTTON_R); Enc(b1a, false, 1); Btn(b1a, OC::CONTROL_BUTTON_R);         // A -> B
    CHECK(b1a.engine.lane[0].bank == 1 && b1a.engine.lane[0].seed == sB, "BK edit: bank %d seed %d", b1a.engine.lane[0].bank, b1a.engine.lane[0].seed);
    CHECK(b1a.engine.BankSeed(0, 0) == sA, "bank A seed lost");
    screen().clear(); b1a.DrawMenu();
    bool pend = false; for (auto &row : screen().text) if (row.find("A>B") != std::string::npos) pend = true;
    CHECK(pend, "a waiting bank switch should show 'BK A>B'");
    Dump(b1a, "bank switch waiting for the next pass");
    for (int t = 0; t < 120000; ++t) b1a.Process(&g);                        // a few bars
    CHECK(b1a.engine.PlayingBank(0) == 1, "bank B never started playing");
    // edit B's seed, copy it to D, then go back to A: A is unchanged, D has the copy
    GoTo(b1a, AppJansFreakout::P_SEED);
    Btn(b1a, OC::CONTROL_BUTTON_R); Enc(b1a, false, 5); Btn(b1a, OC::CONTROL_BUTTON_R);
    const uint16_t sB2 = b1a.engine.lane[0].seed;
    GoTo(b1a, AppJansFreakout::P_COPY);
    Btn(b1a, OC::CONTROL_BUTTON_R);                                           // pick: starts on the next bank (C)
    CHECK(b1a.copy_to == 2, "copy starts at %d", b1a.copy_to);
    Enc(b1a, false, 1); Dump(b1a, "CP >D");
    Btn(b1a, OC::CONTROL_BUTTON_R);                                           // copy
    CHECK(b1a.engine.BankSeed(0, 3) == sB2 && !b1a.isEditing, "copy to D: %d", b1a.engine.BankSeed(0, 3));
    GoTo(b1a, AppJansFreakout::P_BANK);
    Btn(b1a, OC::CONTROL_BUTTON_R); Enc(b1a, false, -1); Btn(b1a, OC::CONTROL_BUTTON_R);        // B -> A
    CHECK(b1a.engine.lane[0].seed == sA && b1a.engine.BankSeed(0, 1) == sB2, "bank A/B seeds after switching back");
    // global BANK: every lane to C
    To(b1a, AppJansFreakout::PAGE_GLOBAL);
    for (int i = 0; i < 5; ++i) Enc(b1a, true, 1);            // v8.3: BPM SWING SYNC KIT RESET BANK
    CHECK(b1a.gcursor == AppJansFreakout::G_BANK, "gcursor %d", b1a.gcursor);
    Btn(b1a, OC::CONTROL_BUTTON_R); Enc(b1a, false, 1); Enc(b1a, false, 1); Btn(b1a, OC::CONTROL_BUTTON_R);
    for (int i = 0; i < 8; ++i) CHECK(b1a.engine.lane[i].bank == 2, "lane %d bank %d", i, b1a.engine.lane[i].bank);
    Dump(b1a, "global page, BANK C");
    // save / restore keeps all four seeds of every lane and the bank
    uint8_t b[1024]; memset(b, 0, sizeof b); util::StreamBufferWriter w(b, sizeof b); size_t n = b1a.SaveAppData(w);
    static AppJansFreakout b2a; b2a.Init(); b2a.engine.running = true; util::StreamBufferReader r(b, n); b2a.RestoreAppData(r);
    for (int i = 0; i < 8; ++i) for (int k = 0; k < 4; ++k)
      CHECK(b2a.engine.BankSeed(i, k) == b1a.engine.BankSeed(i, k), "lane %d bank %d seed", i, k);
    CHECK(b2a.engine.lane[0].bank == 2 && b2a.engine.PlayingBank(0) == 2, "restored bank plays at once");
    // CV on BK (input 1 -> ALL lanes, offset only) picks the bank
    b2a.engine.mod[0].target = jf::kModTargetAll; b2a.engine.mod[0].param = jf::JM_BANK; b2a.engine.mod[0].atten = 20; b2a.engine.mod[0].offset = -20;
    for (int t = 0; t < 120000; ++t) b2a.Process(&g);
    CHECK(b2a.engine.PlayingBank(0) == 0 && b2a.engine.PlayingBank(4) == 0, "CV bank: %d", b2a.engine.PlayingBank(0));
    CHECK(b2a.engine.lane[0].bank == 2, "CV must not change the knob bank");
  }

  // ---- pitch extras (v6) -----------------------------------------------------------------
  { static AppJansFreakout p1; p1.Init(); p1.engine.running = true; OC::IOFrame g;
    To(p1, AppJansFreakout::PAGE_GLOBAL);
    Enc(p1, true, 1); Enc(p1, true, 1); Enc(p1, true, 1);
    Enc(p1, false, 1); Btn(p1, OC::CONTROL_BUTTON_R); Btn(p1, OC::CONTROL_BUTTON_R);   // v8.3: KIT turns to ACID, two presses load
    To(p1, AppJansFreakout::PAGE_LANE, AppJansFreakout::LP_SOUND);
    CHECK(p1.engine.lane[1].octj == 10 && p1.engine.lane[1].repeat == 15 && p1.engine.lane[1].bias == 30, "acid kit extras");
    Enc(p1, true, 1);                                                                    // lane 2 (pitch)
    GoTo(p1, AppJansFreakout::P_BIAS);
    Btn(p1, OC::CONTROL_BUTTON_R); Enc(p1, false, 20); Btn(p1, OC::CONTROL_BUTTON_R);
    GoTo(p1, AppJansFreakout::P_OCTJ);
    Btn(p1, OC::CONTROL_BUTTON_R); Enc(p1, false, -10); Btn(p1, OC::CONTROL_BUTTON_R);
    CHECK(p1.engine.lane[1].bias == 50 && p1.engine.lane[1].octj == 0, "BI %d OJ %d", p1.engine.lane[1].bias, p1.engine.lane[1].octj);
    for (int t = 0; t < 5000; ++t) p1.Process(&g);
    GoTo(p1, AppJansFreakout::P_RANGE);
    Dump(p1, "lane 2 pitch: RG BI RP OJ");
    { int8_t list[AppJansFreakout::P_COUNT]; int n = p1.BuildAll(0, list); bool x = false;
      for (int k = 0; k < n; ++k) x |= list[k] == AppJansFreakout::P_OCTJ || list[k] == AppJansFreakout::P_BIAS || list[k] == AppJansFreakout::P_REPEAT;
      CHECK(!x, "a gate lane should not show the pitch extras"); }
    uint8_t b[1024]; memset(b, 0, sizeof b); util::StreamBufferWriter w(b, sizeof b); size_t n = p1.SaveAppData(w);
    static AppJansFreakout p2; p2.Init(); p2.engine.running = true; util::StreamBufferReader r(b, n); p2.RestoreAppData(r);
    CHECK(n == 953 && p2.engine.lane[1].bias == 50 && p2.engine.lane[1].repeat == 15 && p2.engine.lane[1].octj == 0, "extras save");
  }

  // ---- pattern view style per lane type (v6.2) --------------------------------------------
  { static AppJansFreakout s1; s1.Init(); s1.engine.running = true; OC::IOFrame g;
    for (int k = 0; k < 3000; ++k) s1.Process(&g);
    auto lit = [](int y, int x0, int x1) { int n = 0; for (int x = x0; x <= x1; ++x) n += screen().px[y][x] == '#'; return n; };
    // TRIG, EU 4FLOOR: 16 pads, every pad has a lit top edge (filled or outlined) at y 31
    s1.lane_sel = 0; screen().clear(); s1.DrawMenu();
    int pads = 0; for (int k = 0; k < 16; ++k) { int x = 2 + k * 7 + (k / 4) * 4; pads += screen().px[22][x] == '#' && screen().px[27][x + 5] == '#'; }
    CHECK(pads == 16, "TRIG pads drawn: %d of 16", pads);
    int hollow = 0; for (int k = 0; k < 16; ++k) { int x = 2 + k * 7 + (k / 4) * 4; hollow += screen().px[24][x + 2] != '#'; }
    CHECK(hollow == 12, "4FLOOR should leave 12 empty pads, got %d", hollow);
    // GATE (ACID lane 1): a trace whose low line covers much of y 36
    s1.engine.LoadKit(1); s1.ApplyScales(); s1.engine.ResetPosition();
    for (int k = 0; k < 3000; ++k) s1.Process(&g);
    s1.lane_sel = 0; screen().clear(); s1.DrawMenu();
    CHECK(lit(27, 1, 127) > 40 && lit(23, 1, 127) + lit(20, 1, 127) > 6, "GATE trace: low %d, high %d", lit(27, 1, 127), lit(23, 1, 127) + lit(20, 1, 127));
    // PITCH (ACID lane 2): a full baseline at y 36 and bars above it; taller bar = higher note
    s1.lane_sel = 1; screen().clear(); s1.DrawMenu();
    CHECK(lit(27, 1, 127) == 127, "PITCH baseline %d", lit(27, 1, 127));
    int d0 = -1, j0 = 0, bar0 = 0; bool any = false;
    for (int k = 0; k < 16 && !any; ++k) { int deg, jump; if (s1.engine.StepNote(1, k, deg, jump) && deg > 0) {
      any = true; d0 = deg; j0 = jump; int x = 1 + k * 8 + 2; for (int y = 21; y < 27; ++y) bar0 += screen().px[y][x] == '#'; } }
    CHECK(any && bar0 == 1 + d0 * 5 / 7, "PITCH bar height %d for degree %d (jump %d), want %d", bar0, d0, j0, 1 + d0 * 5 / 7);
    // StepNote agrees with what the lane really plays
    int agree = 0, seen = 0; uint32_t last = 0xFFFFFFFF;
    for (int k = 0; k < 400000 && seen < 64; ++k) { s1.Process(&g); const jf::LaneState &st = s1.engine.st[1];
      if (st.cycle != last) { last = st.cycle; if (!st.active) continue; int deg, jump; ++seen;
        if (s1.engine.StepNote(1, st.step_pos, deg, jump)) {
          int32_t cv = HS::QuantizerLookup(1, 64 + deg + s1.engine.eff[1].trans) + (s1.engine.eff[1].oct + jump) * 1536;
          cv = cv < -15360 ? -15360 : (cv > 15360 ? 15360 : cv);
          agree += cv == st.pitch_target; } } }
    CHECK(seen > 30 && agree == seen, "StepNote matches the played note %d of %d", agree, seen);
    // 32-step TRIG pattern fits the screen
    jf::LaneSettings &l = s1.engine.lane[2]; l.src = jf::SRC_3PO; l.steps = 32; l.rot = 0; s1.engine.ResetPosition();
    for (int k = 0; k < 2000; ++k) s1.Process(&g);
    s1.lane_sel = 2; screen().clear(); s1.DrawMenu();
    CHECK(screen().px[22][124] == '#' || screen().px[22][126] == '#', "32 pads should reach the right edge");
  }

  // ---- stop rewinds to step 1 (v6.3) -------------------------------------------------------
  { static AppJansFreakout r1; r1.Init(); r1.engine.running = true; OC::IOFrame g;
    r1.engine.LoadKit(1); r1.ApplyScales(); r1.engine.ResetPosition();
    r1.engine.lane[0].drift = 100;                                  // lane 1 drifts every pass
    for (int k = 0; k < 120000; ++k) r1.Process(&g);                // several passes
    uint32_t g0, a0, t0; int len0, pos0; r1.engine.PatternOf(0, g0, a0, t0, len0, pos0);
    CHECK(pos0 != 0 || r1.engine.beat != 0, "should be mid-pattern before the stop");
    Zp(r1);                                 // stop
    for (int k = 0; k < 50; ++k) r1.Process(&g);
    CHECK(!r1.engine.running && r1.engine.beat == 0 && r1.engine.frac == 0, "stop: position %u/%u", r1.engine.beat, r1.engine.frac);
    for (int c = 0; c < 8; ++c) CHECK(r1.engine.st[c].cycle == 0, "lane %d not rewound (cycle %u)", c + 1, r1.engine.st[c].cycle);
    uint32_t g1, a1, t1; int len1, pos1; r1.engine.PatternOf(0, g1, a1, t1, len1, pos1);
    CHECK(pos1 == 0 && g1 == g0, "stop keeps the drifted pattern (%08x vs %08x) and shows step 1 (%d)", g1, g0, pos1);
    for (int k = 0; k < 2000; ++k) r1.Process(&g);
    CHECK(r1.engine.beat == 0 && r1.engine.frac == 0, "nothing moves while stopped");
    // start again: the first step to play is step 1 of the pattern
    Zp(r1);
    r1.Process(&g);
    CHECK(r1.engine.running && r1.engine.st[0].step_pos == 0, "start plays step 1 first (step %d)", r1.engine.st[0].step_pos);
    if ((g1 & 1) || ((t1 >> (len1 - 1)) & 1)) CHECK(r1.outputs_[0] > 1536, "step 1 is a hit, so lane 1 should gate at once");
    // RESET on the global page still goes back to the base pattern
    for (int k = 0; k < 120000; ++k) r1.Process(&g);
    r1.page = AppJansFreakout::PAGE_GLOBAL; r1.gcursor = AppJansFreakout::G_RESET;
    Btn(r1, OC::CONTROL_BUTTON_R); r1.Process(&g);
    static AppJansFreakout r2; r2.Init(); r2.engine.running = true; r2.engine.LoadKit(1); r2.ApplyScales(); r2.engine.ResetPosition();
    for (int k = 0; k < 10; ++k) r2.Process(&g);
    uint32_t gb, ab, tb; int lb, pb; r2.engine.PatternOf(0, gb, ab, tb, lb, pb);
    uint32_t gr, ar, tr; int lr, pr; r1.engine.PatternOf(0, gr, ar, tr, lr, pr);
    CHECK(r1.engine.beat == 0 && gr == gb, "RESET: base pattern %08x, got %08x", gb, gr);
  }

  // ---- lane pages SOUND / PATTERN / MOD, hold to mute (v6.4) --------------------------------
  { static AppJansFreakout q; q.Init(); q.engine.running = true; OC::IOFrame g; To(q, AppJansFreakout::PAGE_LANE, AppJansFreakout::LP_SOUND);
    auto has = [&](const char *txt) { screen().clear(); q.DrawMenu(); for (auto &row : screen().text) if (row.find(txt) != std::string::npos) return true; return false; };
    // header: Jan's FO + one square per page, the filled one = this page (5 on a TRIG lane, 5 px apart)
    auto dot = [&](int p) { screen().clear(); q.DrawMenu(); const int x = AppJansFreakout::kPageDotX + p * 5;
      return screen().px[4][x + 1] == '#' ? 2 : (screen().px[3][x] == '#' ? 1 : 0); };   // 2 filled, 1 frame, 0 none
    auto onpage = [&](int p) { for (int k = 0; k < 5; ++k) if (dot(k) != (k == p ? 2 : 1)) return false; return dot(5) == 0; };
    CHECK(q.lane_page == AppJansFreakout::LP_SOUND && has("Jan's FO") && onpage(1), "SOUND: second of five squares filled");
    Press(q, OC::CONTROL_BUTTON_B); CHECK(q.lane_page == AppJansFreakout::LP_PATTERN && onpage(2), "B -> PATTERN, third square");
    Press(q, OC::CONTROL_BUTTON_B); CHECK(q.lane_page == AppJansFreakout::LP_MOD && onpage(3), "B -> MOD (no SCOPE on TRIG), fourth square");
    Press(q, OC::CONTROL_BUTTON_A); Press(q, OC::CONTROL_BUTTON_A); CHECK(q.page == AppJansFreakout::PAGE_LANE && q.lane_page == AppJansFreakout::LP_SOUND && onpage(1), "A, A: back to SOUND");
    // which settings live where (lane 1 TRIG)
    { int8_t a[AppJansFreakout::P_COUNT], b[AppJansFreakout::P_COUNT];
      int na = q.BuildList(0, a, AppJansFreakout::LP_SOUND), nb = q.BuildList(0, b, AppJansFreakout::LP_PATTERN);
      auto in = [](int8_t *l, int n, int p) { for (int k = 0; k < n; ++k) if (l[k] == p) return true; return false; };
      CHECK(in(a, na, AppJansFreakout::P_TYPE) && in(a, na, AppJansFreakout::P_LEVEL) && in(a, na, AppJansFreakout::P_MUTE) && in(a, na, AppJansFreakout::P_RATIO) && a[0] == AppJansFreakout::P_RATIO, "SOUND rows (v7.8: Ratio first)");
      CHECK(!in(b, nb, AppJansFreakout::P_RATIO) && in(b, nb, AppJansFreakout::P_EUCLID) && in(b, nb, AppJansFreakout::P_SEED) && in(b, nb, AppJansFreakout::P_FOLLOW) && !in(b, nb, AppJansFreakout::P_TYPE), "PATTERN rows");
      int8_t all[AppJansFreakout::P_COUNT]; int n = q.BuildAll(0, all);
      CHECK(n == na + nb, "pages cover every row once"); }
    // each page keeps its own cursor
    GoTo(q, AppJansFreakout::P_LEVEL); const int cs = q.cursor;
    GoTo(q, AppJansFreakout::P_SEED);
    Press(q, OC::CONTROL_BUTTON_A);                                   // PATTERN -> SOUND
    CHECK(q.lane_page == AppJansFreakout::LP_SOUND && q.cursor == cs, "SOUND cursor remembered (%d vs %d)", q.cursor, cs);
    // hold mutes and does not change page; a short press does not mute
    Hold(q, OC::CONTROL_BUTTON_L);
    CHECK(q.engine.lane[0].mute == 1 && q.lane_page == AppJansFreakout::LP_SOUND, "hold mutes, page stays");
    Btn(q, OC::CONTROL_BUTTON_L);
    CHECK(q.engine.lane[0].mute == 1 && q.lane_page == AppJansFreakout::LP_SOUND, "v7.5: a short left press does nothing on a lane page");
    Hold(q, OC::CONTROL_BUTTON_L); CHECK(q.engine.lane[0].mute == 0, "hold again unmutes");
    // MOD page on lane 3 (v8.4: a picker; a right press opens the input's CV settings, a left press comes back)
    Enc(q, true, 1); Enc(q, true, 1);                                   // lane 3
    To(q, AppJansFreakout::PAGE_LANE, AppJansFreakout::LP_MOD);       // SOUND -> PATTERN -> MOD
    CHECK(q.lane_page == AppJansFreakout::LP_MOD && q.lane_sel == 2, "on lane 3 MOD");
    CHECK(has("1 --"), "input 1 starts free");
    Btn(q, OC::CONTROL_BUTTON_R);
    CHECK(q.page == AppJansFreakout::PAGE_CV && q.cv_sel == 0 && q.engine.mod[0].target == 3, "right press opens input 1, aimed at lane 3");
    Btn(q, OC::CONTROL_BUTTON_L);
    CHECK(q.page == AppJansFreakout::PAGE_LANE && q.lane_page == AppJansFreakout::LP_MOD && q.engine.mod[0].target == 0 && has("1 --"), "left press: back, and an untouched input is free again");
    Btn(q, OC::CONTROL_BUTTON_R); q.cv_cursor = AppJansFreakout::C_ATTEN;
    Btn(q, OC::CONTROL_BUTTON_R); Enc(q, false, -10); Btn(q, OC::CONTROL_BUTTON_R);   // AT 100 -> 50
    Enc(q, false, 1); Btn(q, OC::CONTROL_BUTTON_R); Enc(q, false, 4); Btn(q, OC::CONTROL_BUTTON_R);     // OS +20
    Btn(q, OC::CONTROL_BUTTON_L);
    CHECK(q.engine.mod[0].target == 3 && q.engine.mod[0].param == jf::JM_DENSITY && q.engine.mod[0].atten == 10 && q.engine.mod[0].offset == 4,
          "input 1 -> lane 3 DN, AT %d OS %d", q.engine.mod[0].atten, q.engine.mod[0].offset);
    CHECK(q.page == AppJansFreakout::PAGE_LANE && q.mod_cursor == 0 && has("1 DN") && has("A50") && has("O+20"), "back on row 1: 1 DN A50 O+20");
    // other inputs: one on lane 5, one on ALL lanes
    q.engine.mod[1].target = 5; q.engine.mod[1].param = jf::JM_LEVEL;
    q.engine.mod[2].target = jf::kModTargetAll; q.engine.mod[2].param = jf::JM_SEED;
    CHECK(has("2 L5") && has("3*SD"), "MOD shows another lane's input as L5 and an ALL input with *");
    Dump(q, "lane 3 MOD page");
    // the edit really moves lane 3: no cable, OS +20 % of DN's range 0..7 -> +1.4 -> DN 0 + 1.4
    for (int k = 0; k < 3000; ++k) q.Process(&g);
    CHECK(q.engine.eff[2].density == 1 || q.engine.eff[2].density == 2, "lane 3 density moved by the offset (0 + 20 %% of 0..7): %d", q.engine.eff[2].density);
    // opening an input that steers another lane, or ALL, changes nothing
    Enc(q, false, 1); Btn(q, OC::CONTROL_BUTTON_R); Btn(q, OC::CONTROL_BUTTON_L);
    Enc(q, false, 1); Btn(q, OC::CONTROL_BUTTON_R); Btn(q, OC::CONTROL_BUTTON_L);
    CHECK(q.engine.mod[1].target == 5 && q.engine.mod[2].target == jf::kModTargetAll && q.engine.mod[2].param == jf::JM_SEED, "opening L5 and ALL inputs keeps them");
    // TG to OFF in the CV settings frees the input
    q.mod_cursor = 0; Btn(q, OC::CONTROL_BUTTON_R); q.cv_cursor = AppJansFreakout::C_TARGET;
    Btn(q, OC::CONTROL_BUTTON_R); for (int k = 0; k < 20; ++k) Enc(q, false, -1); Btn(q, OC::CONTROL_BUTTON_R); Btn(q, OC::CONTROL_BUTTON_L);
    CHECK(q.engine.mod[0].target == 0 && has("1 --"), "TG OFF frees input 1 (target %d)", q.engine.mod[0].target);
    // the left knob steps the inputs in the CV settings; back lands on the last one's row
    Btn(q, OC::CONTROL_BUTTON_R); Enc(q, true, 1); Enc(q, true, 1); Enc(q, true, 1);
    CHECK(q.cv_sel == 3 && q.engine.mod[0].target == 0 && q.engine.mod[3].target == 3, "left knob: input 4, the free ones it passed are free again");
    Btn(q, OC::CONTROL_BUTTON_L); CHECK(q.mod_cursor == 3 && q.engine.mod[3].target == 0, "back on row 4");
    // B from the CV settings goes on as from MOD (to GLOBAL); the input is left as it was
    Btn(q, OC::CONTROL_BUTTON_R); Press(q, OC::CONTROL_BUTTON_B);
    CHECK(q.page == AppJansFreakout::PAGE_GLOBAL && q.engine.mod[3].target == 0, "B from the CV settings: GLOBAL");
    To(q, AppJansFreakout::PAGE_LANE, AppJansFreakout::LP_MOD);
    // the cursor scrolls through all 8 inputs without drawing off screen
    for (int k = 0; k < 30; ++k) { Enc(q, false, 1); screen().clear(); q.DrawMenu(); }
    CHECK(q.mod_cursor == 7 && has("8 "), "MOD cursor reaches input 8 (%d)", q.mod_cursor);
    // a follower's PATTERN page only shows FL
    { int8_t b[AppJansFreakout::P_COUNT]; q.engine.lane[3].follow = 1;
      int nb = q.BuildList(3, b, AppJansFreakout::LP_PATTERN);
      CHECK(nb == 1 && b[0] == AppJansFreakout::P_FOLLOW, "follower PATTERN page = FL only (%d rows)", nb); }
  }

  // ---- v8.0: one page list, B next / A previous, SCOPE only on CV lanes --------------------
  { static AppJansFreakout k; k.Init(); OC::IOFrame g;               // DRUMS: lane 1 TRIG, lane 5 CV
    using A = AppJansFreakout;
    CHECK(k.page == A::PAGE_PLAY, "the app opens on PLAY");
    Zp(k); for (int i = 0; i < 30000; ++i) k.Process(&g);
    const uint32_t b0 = k.engine.beat;
    // B: PLAY SOUND PATTERN MOD GLOBAL PLAY on a TRIG lane (no SCOPE)
    const int fwdP[5] = { A::PAGE_LANE, A::PAGE_LANE, A::PAGE_LANE, A::PAGE_GLOBAL, A::PAGE_PLAY };
    const int fwdL[5] = { A::LP_SOUND, A::LP_PATTERN, A::LP_MOD, -1, -1 };
    for (int i = 0; i < 5; ++i) { Press(k, OC::CONTROL_BUTTON_B);
      CHECK(k.page == fwdP[i] && (fwdL[i] < 0 || k.lane_page == fwdL[i]), "B step %d on a TRIG lane (page %d, lane page %d)", i + 1, k.page, k.lane_page); }
    // A: the same list backwards
    const int bckP[5] = { A::PAGE_GLOBAL, A::PAGE_LANE, A::PAGE_LANE, A::PAGE_LANE, A::PAGE_PLAY };
    const int bckL[5] = { -1, A::LP_MOD, A::LP_PATTERN, A::LP_SOUND, -1 };
    for (int i = 0; i < 5; ++i) { Press(k, OC::CONTROL_BUTTON_A);
      CHECK(k.page == bckP[i] && (bckL[i] < 0 || k.lane_page == bckL[i]), "A step %d on a TRIG lane (page %d, lane page %d)", i + 1, k.page, k.lane_page); }
    k.Process(&g);
    CHECK(k.engine.running && k.engine.beat >= b0, "page buttons never restart or stop");
    // a CV lane has SCOPE between PATTERN and MOD
    k.lane_sel = 4; CHECK(k.HasScope(4), "DRUMS lane 5 has a scope");
    Press(k, OC::CONTROL_BUTTON_B); Press(k, OC::CONTROL_BUTTON_B); Press(k, OC::CONTROL_BUTTON_B);
    CHECK(k.page == A::PAGE_LANE && k.lane_page == A::LP_SCOPE, "B x3 on a CV lane: SCOPE");
    Press(k, OC::CONTROL_BUTTON_B); CHECK(k.lane_page == A::LP_MOD, "SCOPE -> MOD");
    Press(k, OC::CONTROL_BUTTON_A); CHECK(k.lane_page == A::LP_SCOPE, "A: MOD -> SCOPE");
    Press(k, OC::CONTROL_BUTTON_A); CHECK(k.lane_page == A::LP_PATTERN, "A: SCOPE -> PATTERN");
    // squares: 6 on a CV lane, 5 on a TRIG lane; the filled one follows the page
    auto sq = [&](int i) { screen().clear(); k.DrawMenu(); const int x = A::kPageDotX + i * 5;
      return screen().px[4][x + 1] == '#' ? 2 : (screen().px[3][x] == '#' ? 1 : 0); };
    { bool ok = true; for (int i = 0; i < 6; ++i) ok &= sq(i) == (i == 2 ? 2 : 1); ok &= sq(6) == 0;
      CHECK(ok, "CV lane, PATTERN: 6 squares, the third filled"); }
    k.lane_sel = 0;
    { bool ok = true; for (int i = 0; i < 5; ++i) ok &= sq(i) == (i == 2 ? 2 : 1); ok &= sq(5) == 0;
      CHECK(ok, "TRIG lane, PATTERN: 5 squares, the third filled"); }
    // a long A or B press does nothing
    { UI::Event d{UI::EVENT_BUTTON_DOWN, (uint16_t)OC::CONTROL_BUTTON_A, 0}, lp{UI::EVENT_BUTTON_LONG_PRESS, (uint16_t)OC::CONTROL_BUTTON_A, 0},
        lr{UI::EVENT_BUTTON_LONG_RELEASE, (uint16_t)OC::CONTROL_BUTTON_A, 0};
      k.HandleButtonEvent(d); k.HandleButtonEvent(lp); k.HandleButtonEvent(lr);
      CHECK(k.page == A::PAGE_LANE && k.lane_page == A::LP_PATTERN, "long A: no page change");
      UI::Event bd{UI::EVENT_BUTTON_DOWN, (uint16_t)OC::CONTROL_BUTTON_B, 0}, blp{UI::EVENT_BUTTON_LONG_PRESS, (uint16_t)OC::CONTROL_BUTTON_B, 0},
        blr{UI::EVENT_BUTTON_LONG_RELEASE, (uint16_t)OC::CONTROL_BUTTON_B, 0};
      k.HandleButtonEvent(bd); k.HandleButtonEvent(blp); k.HandleButtonEvent(blr);
      CHECK(k.page == A::PAGE_LANE && k.lane_page == A::LP_PATTERN, "long B: no page change"); }
    // A chords (A + encoder, Z + A) do nothing
    { UI::Event d{UI::EVENT_BUTTON_DOWN, (uint16_t)OC::CONTROL_BUTTON_A, 0}, u{UI::EVENT_BUTTON_RELEASE, (uint16_t)OC::CONTROL_BUTTON_A, 0};
      UI::Event e{UI::EVENT_ENCODER, (uint16_t)OC::CONTROL_ENCODER_R, 1}, zd{UI::EVENT_BUTTON_DOWN, (uint16_t)OC::CONTROL_BUTTON_Z, 0};
      UI::Event zu{UI::EVENT_BUTTON_RELEASE, (uint16_t)OC::CONTROL_BUTTON_Z, 0};
      k.HandleButtonEvent(d); k.HandleEncoderEvent(e); k.HandleButtonEvent(u);
      CHECK(k.lane_page == A::LP_PATTERN, "A + encoder: no page change");
      k.HandleButtonEvent(zd); k.HandleButtonEvent(d); k.HandleButtonEvent(u); k.HandleButtonEvent(zu);
      CHECK(k.lane_page == A::LP_PATTERN && k.engine.running, "Z + A: no page change, no stop"); }
    // a short Y changes no page
    for (int pg = 0; pg < A::PAGE_COUNT; ++pg) { k.page = (int8_t)pg;
      Btn(k, OC::CONTROL_BUTTON_Y); CHECK(k.page == pg, "short Y on page %d: stays", pg); }
    k.page = A::PAGE_GLOBAL;
    Btn(k, OC::CONTROL_BUTTON_B); CHECK(k.page == A::PAGE_PLAY, "B: GLOBAL -> PLAY (wraps)");
    Press(k, OC::CONTROL_BUTTON_A); CHECK(k.page == A::PAGE_GLOBAL, "A: PLAY -> GLOBAL (wraps)");
    // leaving PLAY ends adjust mode
    Btn(k, OC::CONTROL_BUTTON_B); Btn(k, OC::CONTROL_BUTTON_R); CHECK(k.page == A::PAGE_PLAY && k.play_adj, "PLAY: adjusting");
    Press(k, OC::CONTROL_BUTTON_A); Btn(k, OC::CONTROL_BUTTON_B); CHECK(k.page == A::PAGE_PLAY && !k.play_adj, "away and back: picking");
    // a lane page that was being edited is not left editing
    To(k, A::PAGE_LANE, A::LP_SOUND); Btn(k, OC::CONTROL_BUTTON_R); CHECK(k.isEditing, "editing a SOUND row");
    Btn(k, OC::CONTROL_BUTTON_B); CHECK(!k.isEditing && k.lane_page == A::LP_PATTERN, "B ends the edit");
    Zp(k); CHECK(!k.engine.running, "Z stops"); }

  // ---- X drop: performance mute group (v6.9) -----------------------------------------------
  { static AppJansFreakout xd; xd.Init(); OC::IOFrame g;               // DRUMS kit
    // assign lanes 1, 2, 4, 6 from the SOUND page: the "X drop" row, one right press each
    const int pick[4] = {0, 1, 3, 5};
    for (int p : pick) { while (xd.lane_sel < p) Enc(xd, true, 1); while (xd.lane_sel > p) Enc(xd, true, -1);
      GoTo(xd, AppJansFreakout::P_XDROP); Btn(xd, OC::CONTROL_BUTTON_R); }
    for (int i = 0; i < 8; ++i) CHECK(xd.engine.lane[i].xdrop == (i == 0 || i == 1 || i == 3 || i == 5), "lane %d xdrop %d", i + 1, xd.engine.lane[i].xdrop);
    { int8_t list[AppJansFreakout::P_COUNT]; int n = xd.BuildList(0, list, AppJansFreakout::LP_SOUND);
      CHECK(n >= 2 && list[n - 2] == AppJansFreakout::P_XDROP && list[n - 1] == AppJansFreakout::P_MUTE, "X drop sits just before Mute"); }
    Zp(xd);
    // run 1.5 beats, press X: the four lanes go quiet at once, the others keep playing
    const int tpb = 8333;                                              // ticks per beat at 120 BPM (60 us)
    for (int i = 0; i < tpb * 3 / 2; ++i) xd.Process(&g);
    Press(xd, OC::CONTROL_BUTTON_X);
    CHECK(xd.engine.x_drop == 1 && xd.engine.x_ret == 0, "X drops");
    int hi[8] = {0};
    for (int i = 0; i < tpb * 4; ++i) { xd.Process(&g); for (int c = 0; c < 8; ++c) if (xd.outputs_[c] > 1536 || (c >= 4 && xd.outputs_[c] != 0)) ++hi[c]; }
    CHECK(hi[0] == 0 && hi[1] == 0 && hi[3] == 0, "dropped trigger lanes stay at 0 V (%d %d %d)", hi[0], hi[1], hi[3]);
    CHECK(xd.outputs_[5] == xd.engine.lane[5].offset * 15360 / 100, "dropped CV lane 6 rests at its offset");
    CHECK(hi[2] > 0 && hi[4] > 0, "lanes 3 and 5 keep playing (%d %d)", hi[2], hi[4]);
    // the strip shows x for the dropped lanes, the SOUND row says OUT
    xd.page = AppJansFreakout::PAGE_LANE; screen().clear(); xd.DrawMenu();
    CHECK(screen().text[1][0] == 'x' || screen().text[1][1] == 'x', "lane 1 shows x in the strip: '%s'", screen().text[1].c_str());
    // press X again mid-bar: they wait for the next bar's 1
    while ((xd.engine.beat & 3) != 1) xd.Process(&g);
    for (int i = 0; i < tpb / 2; ++i) xd.Process(&g);
    Press(xd, OC::CONTROL_BUTTON_X);
    CHECK(xd.engine.x_drop == 1 && xd.engine.x_ret == 1, "second X arms the return");
    uint32_t back_at = 0xFFFFFFFF;
    for (int i = 0; i < tpb * 4 && back_at == 0xFFFFFFFF; ++i) { xd.Process(&g); if (!xd.engine.x_drop) back_at = xd.engine.beat; }
    CHECK(back_at != 0xFFFFFFFF && (back_at & 3) == 0, "returned on a bar's 1 (beat %u)", back_at);
    // lane 1 (kick, every beat) fires right on that beat
    int kick = 0; for (int i = 0; i < 200; ++i) { xd.Process(&g); if (xd.outputs_[0] > 1536) ++kick; }
    CHECK(kick > 0, "kick plays on the bar it returns");
    // a third press during a pending return cancels it (stay out)
    Press(xd, OC::CONTROL_BUTTON_X); Press(xd, OC::CONTROL_BUTTON_X); Press(xd, OC::CONTROL_BUTTON_X);
    CHECK(xd.engine.x_drop == 1 && xd.engine.x_ret == 0, "X, X, X: out, return armed, return cancelled");
    // a reset (trigger input 2, GLOBAL RESET) is the bar's 1: armed lanes come back with it
    Press(xd, OC::CONTROL_BUTTON_X); xd.engine.reset_req = 2; xd.Process(&g);
    CHECK(xd.engine.x_drop == 0, "a reset brings armed X lanes back");
    // stopped: X toggles at once both ways
    Press(xd, OC::CONTROL_BUTTON_X); Zp(xd); xd.Process(&g);
    CHECK(!xd.engine.running, "stopped");
    Press(xd, OC::CONTROL_BUTTON_X); CHECK(xd.engine.x_drop == 0, "stopped: X brings them back at once");
    // the lane's own mute is separate from X
    xd.engine.lane[0].mute = 1; Press(xd, OC::CONTROL_BUTTON_X); Press(xd, OC::CONTROL_BUTTON_X);
    CHECK(xd.engine.lane[0].mute == 1, "X never unmutes a muted lane");
    // saved with the preset; x_drop itself is not saved
    Press(xd, OC::CONTROL_BUTTON_X);
    uint8_t b[1024]; memset(b, 0, sizeof b); util::StreamBufferWriter w(b, sizeof b); size_t n = xd.SaveAppData(w);
    static AppJansFreakout xr; xr.Init(); util::StreamBufferReader r(b, n); xr.RestoreAppData(r);
    CHECK(n == 953 && xr.engine.lane[5].xdrop == 1 && xr.engine.lane[2].xdrop == 0 && xr.engine.x_drop == 0, "X drop saved per lane, starts all in");
    // a kit load keeps the X choices
    xr.engine.LoadKit(1); CHECK(xr.engine.lane[3].xdrop == 1, "kit keeps X drop"); }

  { static AppJansFreakout v1; v1.Init(); To(v1, AppJansFreakout::PAGE_CV);
    auto sq = [&](int i) { screen().clear(); v1.DrawMenu(); const int x = AppJansFreakout::kPageDotX + i * 5; return screen().px[4][x + 1] == '#'; };
    { bool txt = false; for (auto &row : screen().text) txt |= row.find("Jan's FO") != std::string::npos;
      CHECK(txt && sq(3) && !sq(2) && !sq(4), "CV settings header: Jan's FO, the MOD square (fourth) filled"); }
    Btn(v1, OC::CONTROL_BUTTON_DOWN);
    CHECK(v1.page == AppJansFreakout::PAGE_GLOBAL && sq(4) && !sq(3), "GLOBAL page header: fifth square filled");
    // SYNC MIDI's MIDI stays clear of the run mark (x 122)
    v1.engine.ext_sync = true; v1.engine.ext_ppqn = 24; screen().clear(); v1.DrawMenu();
    { int last = -1; for (int x = 0; x < 121; ++x) for (int y = 0; y < 9; ++y) if (screen().px[y][x] == '#') last = x;
      CHECK(last <= 119, "MIDI runs to x %d, into the run mark", last); }
    v1.engine.ext_sync = false;
    screen().clear(); v1.DrawMenu(); bool ver = false;
    for (auto &row : screen().text) if (row.find("v" JF_APP_VERSION) != std::string::npos) ver = true;
    CHECK(ver, "global page should show the app version"); }
  CHECK(screen().bad_chars == 0, "%d characters the firmware font cannot draw", screen().bad_chars);
  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails != 0;
}
