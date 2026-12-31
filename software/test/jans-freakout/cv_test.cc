// v7.0 CV lanes: new shapes (RAMPUP, RAMPDN, SQUARE), skew, CV on skew, the mini scope on the
// SOUND page and the full SCOPE page (4th lane page, CV lanes only).
// g++ -std=c++17 -Istub -I.. cv_test.cc -o cv_test && ./cv_test
#include "HSApplication.h"
#define private public
#include "JansFreakout.h"
#undef private
#include <cmath>
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static void Enc(AppJansFreakout &a, bool left, int v) { UI::Event e{UI::EVENT_ENCODER, (uint16_t)(left ? OC::CONTROL_ENCODER_L : OC::CONTROL_ENCODER_R), v}; a.HandleEncoderEvent(e); }
static void Btn(AppJansFreakout &a, int c) { UI::Event d{UI::EVENT_BUTTON_DOWN, (uint16_t)c, 0}, e{UI::EVENT_BUTTON_PRESS, (uint16_t)c, 0}; a.HandleButtonEvent(d); a.HandleButtonEvent(e); }
static uint32_t Ph(double p) { return (uint32_t)(p * 4294967295.0); }
static int Lit(int y0, int y1) { int n = 0; for (int y = y0; y <= y1; ++y) for (int x = 0; x < 128; ++x) n += screen().px[y][x] == '#'; return n; }
static bool Has(const char *t) { for (auto &r : screen().text) if (r.find(t) != std::string::npos) return true; return false; }

int main() {
  using jf::Engine;
  jf::LaneSettings ls; jf::LaneState st;
  ls.type = jf::TYPE_CV; ls.width = 50;
  // ---- new shapes
  ls.shape = jf::SHAPE_RAMP_UP;
  CHECK(Engine::EvalShape(ls, st, 0) < -32000 && abs(Engine::EvalShape(ls, st, Ph(0.5))) < 200 && Engine::EvalShape(ls, st, Ph(0.999)) > 32000, "RAMPUP -1..+1");
  { bool up = true; int prev = -40000; for (int i = 0; i < 1000; ++i) { int v = Engine::EvalShape(ls, st, Ph(i / 1000.0)); up &= v >= prev; prev = v; } CHECK(up, "RAMPUP rises all the way"); }
  ls.shape = jf::SHAPE_RAMP_DOWN;
  CHECK(Engine::EvalShape(ls, st, 0) > 32000 && Engine::EvalShape(ls, st, Ph(0.999)) < -32000, "RAMPDN +1..-1");
  ls.shape = jf::SHAPE_SQUARE; ls.width = 25;
  CHECK(Engine::EvalShape(ls, st, Ph(0.1)) == 32767 && Engine::EvalShape(ls, st, Ph(0.3)) == -32767 && Engine::EvalShape(ls, st, Ph(0.9)) == -32767, "SQUARE: + for WD %%, then -");
  ls.width = 50;
  // ---- skew 0 changes nothing
  ls.shape = jf::SHAPE_SINE; ls.skew = 0;
  { int worst = 0; for (int i = 0; i < 1000; ++i) { double p = i / 1000.0; int want = (int)(sin(6.2831853 * p) * 32767.0); worst = std::max(worst, abs(Engine::EvalShape(ls, st, Ph(p)) - want)); }
    CHECK(worst <= 2, "skew 0 = the plain sine (off by %d)", worst); }
  // ---- skew moves the peak of a triangle: -100 near the start, +40 at 69.6 %, +100 near the end
  ls.shape = jf::SHAPE_TRIANGLE;
  auto peak = [&](int sk) { ls.skew = (int8_t)sk; int best = -40000, at = 0; for (int i = 0; i < 2000; ++i) { int v = Engine::EvalShape(ls, st, Ph(i / 2000.0)); if (v > best) { best = v; at = i; } } return at / 2000.0; };
  CHECK(peak(-100) < 0.02, "skew -100: peak at %.3f", peak(-100));
  CHECK(fabs(peak(40) - 0.696) < 0.01, "skew +40: peak at %.3f (want 0.696)", peak(40));
  CHECK(peak(100) > 0.98, "skew +100: peak at %.3f", peak(100));
  CHECK(fabs(peak(0) - 0.5) < 0.01, "skew 0: peak in the middle");
  // ---- a skewed sine has no jumps
  ls.shape = jf::SHAPE_SINE;
  { int worst = 0; for (int sk = -100; sk <= 100; sk += 10) { ls.skew = (int8_t)sk; int prev = Engine::EvalShape(ls, st, 0);
      for (int i = 1; i <= 4000; ++i) { int v = Engine::EvalShape(ls, st, Ph(i / 4000.0)); worst = std::max(worst, abs(v - prev)); prev = v; } }
    CHECK(worst < 3000, "skewed sines stay smooth (largest step %d per 1/4000 cycle)", worst); }
  ls.skew = 0;
  // ---- every shape stays in range at every skew
  { bool ok = true; for (int sh = 0; sh < jf::SHAPE_COUNT; ++sh) for (int sk = -100; sk <= 100; sk += 25) { ls.shape = (uint8_t)sh; ls.skew = (int8_t)sk;
      for (int i = 0; i < 512; ++i) { int v = Engine::EvalShape(ls, st, Ph(i / 512.0)); ok &= v >= -32767 && v <= 32767; } } CHECK(ok, "all shapes in range"); }
  ls.skew = 0;
  // ---- shape order on screen: SQUARE after RATCH4, ramps after TRI, PITCH last
  CHECK(jf::kShapeOrder[jf::ShapeOrderIndex(jf::SHAPE_RATCHET4) + 1] == jf::SHAPE_SQUARE, "order: RATCH4 then SQUARE");
  CHECK(jf::kShapeOrder[jf::ShapeOrderIndex(jf::SHAPE_TRIANGLE) + 1] == jf::SHAPE_RAMP_UP, "order: TRI then RAMPUP");
  CHECK(jf::kShapeOrder[jf::SHAPE_COUNT - 1] == jf::SHAPE_PITCH, "order: PITCH last");
  { bool all = true; for (int sh = 0; sh < jf::SHAPE_COUNT; ++sh) all &= jf::kShapeOrder[jf::ShapeOrderIndex(sh)] == sh; CHECK(all, "every shape is in the order once"); }
  // ---- the engine plays a ramp on a CV lane, and CV moves skew
  { static jf::Engine e; e.Init(); e.lane[4].shape = jf::SHAPE_RAMP_UP; e.lane[4].level = 100; e.lane[4].ratio = (uint8_t)jf::FindRatio(1, 1); e.ResetPosition();
    int rises = 0, prev = -999999; for (int t = 0; t < 6000; ++t) { e.Tick(); if (e.out[4] > prev) ++rises; prev = e.out[4]; }
    CHECK(rises > 5000, "lane 5 output ramps up (%d rising ticks)", rises);
    e.mod[0].target = 5; e.mod[0].param = jf::JM_SKEW; e.mod[0].offset = 10;  // +50 % of the -100..100 range = +100
    for (int t = 0; t < 100; ++t) e.Tick();
    CHECK(e.eff[4].skew == 100 && e.lane[4].skew == 0, "CV moves skew (eff %d, knob %d)", e.eff[4].skew, e.lane[4].skew);
    CHECK(!strcmp(jf::kModInfo[jf::JM_SKEW].name, "SK"), "mod name SK"); }

  // ---- attack / decay (v7.2)
  ls.shape = jf::SHAPE_TRIANGLE; ls.skew = 0; ls.width = 50;
  auto pk = [&]() { int best = -40000, at = 0; for (int i = 0; i < 4000; ++i) { int v = Engine::EvalShape(ls, st, Ph(i / 4000.0)); if (v > best) { best = v; at = i; } } return at / 4000.0; };
  ls.att = 50; ls.dec = 50;
  { int worst = 0; ls.att = 50; ls.dec = 50; jf::LaneSettings plain = ls;
    for (int i = 0; i < 500; ++i) worst = std::max(worst, abs(Engine::EvalShape(ls, st, Ph(i / 500.0)) - Engine::EvalShape(plain, st, Ph(i / 500.0))));
    CHECK(worst == 0, "A50 D50 = as drawn"); }
  ls.att = 25; ls.dec = 25;
  CHECK(fabs(pk() - 0.25) < 0.01, "A25 D25: peak at %.3f (want 0.25)", pk());
  { bool rest = true; for (int i = 0; i < 100; ++i) rest &= Engine::EvalShape(ls, st, Ph(0.51 + i * 0.0048)) < -32000;
    CHECK(rest, "A25 D25: second half rests at the bottom"); }
  ls.att = 10; ls.dec = 60;
  CHECK(fabs(pk() - 0.10) < 0.01, "A10 D60: peak at %.3f", pk());
  CHECK(Engine::EvalShape(ls, st, Ph(0.9)) < -32000, "A10 D60: rests after 70 %%");
  ls.att = 80; ls.dec = 60;                                           // 140 %: scaled to fit
  CHECK(fabs(pk() - 0.5714) < 0.01, "A80 D60: peak at %.3f (want 0.571)", pk());
  ls.att = 25; ls.dec = 25; ls.skew = 60;                             // skew bends inside the window
  CHECK(fabs(pk() - 0.397) < 0.01, "A25 D25 S+60: peak at %.3f (want 0.397)", pk());
  ls.skew = 0;
  ls.shape = jf::SHAPE_RATCHET4; ls.width = 50;
  { bool low = true; for (int i = 0; i < 100; ++i) low &= Engine::EvalShape(ls, st, Ph(0.6 + i * 0.004)) == 0; CHECK(low, "a ratchet stays low in the rest"); }
  ls.shape = jf::SHAPE_RAMP_UP;
  CHECK(Engine::EvalShape(ls, st, Ph(0.8)) > 32000, "RAMPUP holds at the top in the rest");
  { bool ok = true; for (int sh = 0; sh < jf::SHAPE_COUNT; ++sh) for (int at = 1; at <= 100; at += 33) for (int dc = 1; dc <= 100; dc += 33) {
      ls.shape = (uint8_t)sh; ls.att = (uint8_t)at; ls.dec = (uint8_t)dc;
      for (int i = 0; i < 256; ++i) { int v = Engine::EvalShape(ls, st, Ph(i / 256.0)); ok &= v >= -32767 && v <= 32767; } } CHECK(ok, "all shapes in range at all A/D"); }
  ls.att = 50; ls.dec = 50;
  { static jf::Engine e; e.Init(); e.mod[1].target = 6; e.mod[1].param = jf::JM_ATTACK; e.mod[1].offset = -10;   // -50 % of 1..100
    for (int t = 0; t < 100; ++t) e.Tick();
    CHECK(e.eff[5].att == 1 && e.lane[5].att == 50, "CV moves attack (eff %d)", e.eff[5].att);
    CHECK(!strcmp(jf::kModInfo[jf::JM_ATTACK].name, "AK") && !strcmp(jf::kModInfo[jf::JM_DECAY].name, "DK"), "mod names AK DK"); }

  // ---- app: rows, pages, header squares
  static AppJansFreakout a; a.Init(); OC::IOFrame f;                 // DRUMS: lanes 1-4 TRIG, 5-8 CV
  a.engine.running = true; for (int t = 0; t < 3000; ++t) a.Process(&f);
  { typedef AppJansFreakout A; int8_t list[A::P_COUNT]; int n = a.BuildList(4, list, A::LP_SOUND);
    const int8_t want[] = { A::P_RATIO, A::P_TYPE, A::P_SHAPE, A::P_LEVEL, A::P_OFFSET, A::P_WIDTH, A::P_ATT, A::P_DEC, A::P_SKEW, A::P_RESTART, A::P_RISER, A::P_XDROP, A::P_MUTE };
    bool same = n == (int)sizeof want; for (int k = 0; same && k < n; ++k) same = list[k] == want[k];
    CHECK(same, "CV lane SOUND order (v8.3): Ratio, Type, Shape, Level, Offset, Width, Attack, Decay, Skew, Restart, Riser, X drop, Mute");
    n = a.BuildList(0, list, AppJansFreakout::LP_SOUND); bool sk = false; for (int k = 0; k < n; ++k) sk |= list[k] == AppJansFreakout::P_SKEW;
    CHECK(!sk, "TRIG lane: no Skew"); }
  // TRIG lane: 3 pages, 3 squares
  CHECK(!a.HasScope(0) && a.HasScope(4), "scope on CV lanes only");
  a.page = AppJansFreakout::PAGE_LANE; a.lane_page = AppJansFreakout::LP_SOUND;   // v8.0: the app opens on PLAY
  Btn(a, OC::CONTROL_BUTTON_B); CHECK(a.lane_page == AppJansFreakout::LP_PATTERN, "v8.0 B: SOUND -> PATTERN");
  Btn(a, OC::CONTROL_BUTTON_B); CHECK(a.lane_page == AppJansFreakout::LP_MOD, "TRIG lane: B skips SCOPE, PATTERN -> MOD");
  Btn(a, OC::CONTROL_BUTTON_A); Btn(a, OC::CONTROL_BUTTON_A);
  CHECK(a.page == AppJansFreakout::PAGE_LANE && a.lane_page == AppJansFreakout::LP_SOUND, "A x2: MOD -> PATTERN -> SOUND");
  screen().clear(); a.DrawMenu(); CHECK(screen().px[3][AppJansFreakout::kPageDotX + 25] != '#', "TRIG lane: 5 squares, no 6th");
  // CV lane 5: 4 pages, 4 squares
  for (int i = 0; i < 4; ++i) Enc(a, true, 1);
  CHECK(a.lane_sel == 4, "lane 5");
  screen().clear(); a.DrawMenu(); CHECK(screen().px[3][AppJansFreakout::kPageDotX + 25] == '#', "CV lane: 6 squares (SCOPE has one)");
  CHECK(Lit(20, 28) > 100, "SOUND page of a CV lane shows the mini scope (%d px)", Lit(20, 28));
  Btn(a, OC::CONTROL_BUTTON_B); Btn(a, OC::CONTROL_BUTTON_B);
  CHECK(a.lane_page == AppJansFreakout::LP_SCOPE, "CV lane: B, B = SOUND -> PATTERN -> SCOPE");
  screen().clear(); screen().bad_chars = 0; a.DrawMenu();
  CHECK(Has("5 RT/4") && Has("SINE") && Has("--") && Has("LV100") && Has("OF0") && Has("WD50"), "scope rows: '%s' / '%s'", screen().text[0].c_str(), screen().text[1].c_str());
  CHECK(screen().bad_chars == 0, "scope page: font draws every character");
  CHECK(Lit(22, 62) > 150, "full scope drawn (%d px)", Lit(22, 62));
  { int c = 0; for (int x = 0; x < 128; x += 4) c += screen().px[43][x] == '#'; CHECK(c >= 28, "0 V line at y 43 (%d)", c); }
  Btn(a, OC::CONTROL_BUTTON_A); CHECK(a.lane_page == AppJansFreakout::LP_PATTERN, "A on SCOPE: back to PATTERN");
  Btn(a, OC::CONTROL_BUTTON_B); Btn(a, OC::CONTROL_BUTTON_B); CHECK(a.lane_page == AppJansFreakout::LP_MOD, "B on to MOD");
  Btn(a, OC::CONTROL_BUTTON_A); CHECK(a.lane_page == AppJansFreakout::LP_SCOPE, "A from MOD: back to SCOPE");
  // v7.8 cursor: ratio, shape, dotted lane, level, offset, width, attack, decay, skew
  CHECK(a.scope_cursor == AppJansFreakout::SF_RATIO, "cursor starts on the ratio");
  { const int r0 = a.engine.lane[4].ratio;
    Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(a.engine.lane[4].ratio == r0 + 1, "scope ratio edit (%d -> %d)", r0, a.engine.lane[4].ratio);
    Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, -1); Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(a.engine.lane[4].ratio == r0, "scope ratio back"); }
  Enc(a, false, 1); CHECK(a.scope_cursor == AppJansFreakout::SF_SHAPE, "then the shape");
  Btn(a, OC::CONTROL_BUTTON_R); for (int i = 0; i < 40; ++i) Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R);
  CHECK(a.engine.lane[4].shape == jf::SHAPE_SMOOTH_RANDOM, "shape stops at SMOOTH, not PITCH (%d)", a.engine.lane[4].shape);
  Btn(a, OC::CONTROL_BUTTON_R); for (int i = 0; i < 40; ++i) Enc(a, false, -1); Btn(a, OC::CONTROL_BUTTON_R);
  CHECK(a.engine.lane[4].shape == jf::SHAPE_GATE, "shape goes down to GATE");
  Btn(a, OC::CONTROL_BUTTON_R); for (int i = 0; i < 3; ++i) Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R);
  CHECK(a.engine.lane[4].shape == jf::SHAPE_SQUARE, "GATE +3 = SQUARE");
  Enc(a, false, 1); CHECK(a.scope_cursor == AppJansFreakout::SF_VS, "then the dotted lane");
  Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, 1); CHECK(a.scope_vs == 6, "dotted: lane 6 (%d)", a.scope_vs);
  Enc(a, false, 1); Enc(a, false, 1); Enc(a, false, 1); CHECK(a.scope_vs == 8, "dotted stops at lane 8 (%d)", a.scope_vs);
  Enc(a, false, -1); Enc(a, false, -1); Enc(a, false, -1); CHECK(a.scope_vs == 0, "dotted: lanes 1-5 skipped, back to none (%d)", a.scope_vs);
  Enc(a, false, 1); Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R);
  Enc(a, false, 1); CHECK(a.scope_cursor == AppJansFreakout::SF_LEVEL, "then the level");
  Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, -20); Btn(a, OC::CONTROL_BUTTON_R);
  CHECK(a.engine.lane[4].level == 80, "scope level edit (%d)", a.engine.lane[4].level);
  Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, 10); Btn(a, OC::CONTROL_BUTTON_R);
  CHECK(a.engine.lane[4].offset == 10, "scope offset edit (%d)", a.engine.lane[4].offset);
  Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, -30); Btn(a, OC::CONTROL_BUTTON_R);
  CHECK(a.engine.lane[4].width == 20, "scope width edit (%d)", a.engine.lane[4].width);
  screen().clear(); a.DrawMenu();
  CHECK(Has("LV80") && Has("OF10") && Has("WD20") && !Has("AK"), "row 2 on level / offset / width: '%s'", screen().text[1].c_str());
  Enc(a, false, 1); CHECK(a.scope_cursor == AppJansFreakout::SF_ATT, "then attack");
  screen().clear(); a.DrawMenu();
  CHECK(Has("AK50") && Has("DK50") && Has("SK0") && !Has("LV"), "row 2 swaps to attack / decay / skew: '%s'", screen().text[1].c_str());
  Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, -20); Btn(a, OC::CONTROL_BUTTON_R);
  CHECK(a.engine.lane[4].att == 30, "scope attack edit (%d)", a.engine.lane[4].att);
  Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, -10); Btn(a, OC::CONTROL_BUTTON_R);
  CHECK(a.engine.lane[4].dec == 40, "scope decay edit (%d)", a.engine.lane[4].dec);
  Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, -55); Btn(a, OC::CONTROL_BUTTON_R);
  CHECK(a.engine.lane[4].skew == -55, "scope skew edit (%d)", a.engine.lane[4].skew);
  // v8.0: the "now" marker field after skew; a right press switches line / tick, no edit mode
  Enc(a, false, 1); CHECK(a.scope_cursor == AppJansFreakout::SF_MARK && !a.scope_tick, "then the now marker, LINE by default");
  screen().clear(); screen().bad_chars = 0; a.DrawMenu(); CHECK(Has("NOW LINE") && screen().bad_chars == 0, "row 2 'NOW LINE': '%s'", screen().text[1].c_str());
  Btn(a, OC::CONTROL_BUTTON_R); CHECK(a.scope_tick && !a.isEditing, "right press: TICK at once");
  screen().clear(); a.DrawMenu(); CHECK(Has("NOW TICK"), "row 2 'NOW TICK'");
  Btn(a, OC::CONTROL_BUTTON_R); CHECK(!a.scope_tick && !a.isEditing, "again: LINE");
  Enc(a, false, 1); CHECK(a.scope_cursor == AppJansFreakout::SF_MARK, "the now marker is the last field");
  Enc(a, false, -1); CHECK(a.scope_cursor == AppJansFreakout::SF_SKEW, "back to skew");
  for (int t = 0; t < 2000; ++t) a.Process(&f);
  screen().clear(); screen().bad_chars = 0; a.DrawMenu();
  CHECK(Has("SQUARE") && Has("AK30") && Has("DK40") && Has("SK-55") && Has("+7"), "scope rows after edits: '%s' / '%s'", screen().text[0].c_str(), screen().text[1].c_str());
  for (int i = 0; i < 3; ++i) Enc(a, false, -1);
  screen().clear(); a.DrawMenu(); CHECK(Has("LV80") && Has("OF10") && Has("WD20"), "back on width: row 2 swaps back");
  for (int i = 0; i < 9; ++i) Enc(a, false, -1); CHECK(a.scope_cursor == AppJansFreakout::SF_RATIO, "cursor stops at the ratio");
  // v8.0: the now marker on both scopes. Line = a dot on every even row of the "now" column; tick = 3 px above (full) / edge dots (mini)
  { auto col = [&](int x, int y0, int y1) { int n = 0; for (int y = y0; y <= y1; y += 2) n += screen().px[y][x] == '#'; return n; };
    auto now = [&]() { return (int)(((uint64_t)a.engine.st[4].phase * 128u) >> 32); };
    bool line = true, moved = false; int x0 = -1;
    for (int k = 0; k < 6; ++k) { for (int t = 0; t < 1500; ++t) a.Process(&f);
      screen().clear(); a.DrawMenu(); const int x = now(); line &= col(x, 24, 62) == 20; if (x0 >= 0 && x != x0) moved = true; x0 = x; }
    CHECK(line && moved, "SCOPE page: a dotted line through the wave at now (line %d), and it moves (%d)", line, moved);
    a.scope_tick = true; screen().clear(); a.DrawMenu(); { const int x = now();
      CHECK(screen().px[22][x] == '#' && col(x, 24, 62) < 20, "tick mode: the tick above, no dotted line (%d)", col(x, 24, 62)); }
    const int8_t lp = a.lane_page; a.lane_page = AppJansFreakout::LP_SOUND; a.cursor = 0;
    screen().clear(); a.DrawMenu(); { const int x = now(); CHECK(screen().px[20][x] == '#' && screen().px[28][x] == '#', "mini scope tick mode: edge dots"); }
    a.scope_tick = false; screen().clear(); a.DrawMenu(); { const int x = now(); CHECK(col(x, 20, 28) == 5, "mini scope: dotted line, 5 dots (%d)", col(x, 20, 28)); }
    a.lane_page = lp; }
  // widest values still fit their columns
  { auto &L = a.engine.lane[4]; const int8_t r = L.ratio, sk = L.skew; const int lv = L.level, of = L.offset;
    L.ratio = 0; L.level = -100; L.offset = -100; L.width = 100;
    screen().clear(); screen().bad_chars = 0; a.DrawMenu();
    CHECK(screen().bad_chars == 0 && Has("RT/16384") && Has("SQUARE") && Has("LV-100") && Has("OF-100") && Has("WD100"), "widest row 2: '%s' / '%s'", screen().text[0].c_str(), screen().text[1].c_str());
    a.scope_cursor = AppJansFreakout::SF_SKEW; L.skew = -100; L.att = 100; L.dec = 100;
    screen().clear(); a.DrawMenu(); CHECK(Has("AK100") && Has("DK100") && Has("SK-100"), "widest envelope row: '%s'", screen().text[1].c_str());
    L.ratio = r; L.skew = sk; L.level = (decltype(L.level))lv; L.offset = (decltype(L.offset))of; L.width = 20; L.att = 30; L.dec = 40; a.scope_cursor = AppJansFreakout::SF_RATIO; }
  // left turn on SCOPE: only CV lanes
  Enc(a, true, -1); CHECK(a.lane_sel == 4, "no CV lane left of 5: stays on 5");
  Enc(a, true, 1); CHECK(a.lane_sel == 5 && a.lane_page == AppJansFreakout::LP_SCOPE, "right: lane 6, still SCOPE");
  Enc(a, true, 1); CHECK(a.lane_sel == 6 && a.scope_vs == 0, "lane 7: it was the dotted lane, so dotted goes off");
  // a lane that loses its scope falls back to SOUND
  a.engine.SetType(6, jf::TYPE_TRIG); Enc(a, false, 0);
  CHECK(a.lane_page == AppJansFreakout::LP_SOUND, "lane turned TRIG: back to SOUND");
  // every shape and skew draws on the scope page with the firmware font and inside the screen
  { a.engine.SetType(6, jf::TYPE_CV); a.lane_sel = 6; a.lane_page = AppJansFreakout::LP_SCOPE; a.scope_vs = 8; int bad = 0;
    for (int sh = 0; sh < jf::SHAPE_COUNT; ++sh) { if (sh == jf::SHAPE_PITCH) continue;
      for (int sk = -100; sk <= 100; sk += 50) { a.engine.lane[6].shape = (uint8_t)sh; a.engine.lane[6].skew = (int8_t)sk; a.engine.lane[6].width = 100;
        for (int t = 0; t < 20; ++t) a.Process(&f);
        screen().clear(); screen().bad_chars = 0; a.DrawMenu(); bad += screen().bad_chars;
        CHECK(Lit(22, 62) > 60, "shape %d skew %d: scope too empty (%d)", sh, sk, Lit(22, 62)); } }
    CHECK(bad == 0, "%d characters the font cannot draw", bad); }
  // Skew row on SOUND: value with a sign
  a.lane_page = AppJansFreakout::LP_SOUND; a.engine.lane[6].skew = 30; a.cursor = 0;
  screen().clear(); a.DrawMenu();
  { a.cursor = 8; screen().clear(); a.DrawMenu(); CHECK(Has("Skew") && Has("+30"), "SOUND row 'Skew +30'"); }
  // save: skew round trip, 953 bytes; v6 saves load with skew 0
  { a.engine.lane[5].skew = -77;
    uint8_t b[1024]; memset(b, 0, sizeof b); util::StreamBufferWriter w(b, sizeof b); size_t n = a.SaveAppData(w);
    static AppJansFreakout r; r.Init(); util::StreamBufferReader rd(b, n); r.RestoreAppData(rd);
    CHECK(n == 953 && r.engine.lane[5].skew == -77 && r.engine.lane[6].skew == 30 && r.engine.lane[4].att == 30 && r.engine.lane[4].dec == 40, "skew, attack and decay saved (%zu bytes)", n); }
  // changing type puts skew, attack and decay back to "as drawn" (and offset to 0)
  { static AppJansFreakout t; t.Init(); auto &L = t.engine.lane[2];
    t.engine.SetType(2, jf::TYPE_CV); L.skew = 40; L.att = 10; L.dec = 20; L.offset = 30;
    t.engine.SetType(2, jf::TYPE_GATE); t.engine.SetType(2, jf::TYPE_CV);
    CHECK(L.skew == 0 && L.att == 50 && L.dec == 50 && L.offset == 0 && L.shape == jf::SHAPE_SINE, "SetType resets SK AK DK OF"); }
  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails != 0;
}
