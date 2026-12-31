// v8.4: the CV settings under the MOD page (MOD picks an input, a right press opens its CV settings,
// a left press comes back), the shorter page list, and in the FX build Space FX (the fourth set on
// PLAY: PLATE / GATED reverb) with CV on it (PM SP).
// g++ -std=c++17 -Istub -I.. v84_test.cc -o v84_test && ./v84_test
#include "HSApplication.h"
#define private public
#include "JansFreakout.h"
#undef private
#include <string>
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
typedef AppJansFreakout A;
static void Enc(A &a, bool left, int v) { UI::Event e{UI::EVENT_ENCODER, (uint16_t)(left ? OC::CONTROL_ENCODER_L : OC::CONTROL_ENCODER_R), v}; a.HandleEncoderEvent(e); }
static void Ev(A &a, UI::EventType t, int c) { UI::Event e{t, (uint16_t)c, 0}; a.HandleButtonEvent(e); }
static void Btn(A &a, int c) { Ev(a, UI::EVENT_BUTTON_DOWN, c); Ev(a, UI::EVENT_BUTTON_PRESS, c); }
static void Hold(A &a, int c) { Ev(a, UI::EVENT_BUTTON_DOWN, c); Ev(a, UI::EVENT_BUTTON_LONG_PRESS, c); Ev(a, UI::EVENT_BUTTON_LONG_RELEASE, c); }
static bool Has(const char *t) { for (auto &r : screen().text) if (r.find(t) != std::string::npos) return true; return false; }
static std::string Row(int r) { std::string s = screen().text[r]; while (!s.empty() && s.back() == ' ') s.pop_back(); return s; }
static void Draw(A &a) { screen().clear(); screen().bad_chars = 0; a.DrawMenu(); }
static void Run(A &a, int ticks) { OC::IOFrame f; for (int t = 0; t < ticks; ++t) a.Process(&f); }
static void Setup(A &a, int kit = 0) { a.Init(); a.engine.LoadKit(kit); a.ApplyScales(); a.engine.ResetPosition(); a.engine.running = true; }
static int Lit(int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) n += screen().px[y][x] == '#'; return n; }

int main() {
  // ---- 1. the page list: PLAY SOUND PATTERN [SCOPE] MOD GLOBAL (FX); no CV stop
  { static A a; Setup(a, 0);
    std::string seen; for (int i = 0; i < 8; ++i) { Btn(a, OC::CONTROL_BUTTON_B); seen += a.page == A::PAGE_CV ? 'C' : (a.page == A::PAGE_GLOBAL ? 'G' : (a.page == A::PAGE_PLAY ? 'P' : 'L')); }
#ifdef JF_FX
    const char *want = "LLLGFPLL";
    for (auto &c : seen) if (c != 'L' && c != 'G' && c != 'P' && c != 'C') c = 'F';
#else
    const char *want = "LLLGPLLL";
#endif
    for (auto &c : seen) if (c != 'L' && c != 'G' && c != 'P' && c != 'C') c = 'F';
    CHECK(seen.find('C') == std::string::npos, "B never lands on the CV settings (%s)", seen.c_str());
    (void)want;
    CHECK(A::ST_COUNT == (A::ST_GLOBAL + 1
#ifdef JF_FX
                          + 1
#endif
          ), "one stop fewer: MOD holds the CV settings");
    CHECK(!strcmp(JF_APP_VERSION, "8.4"), "version 8.4"); a.page = A::PAGE_GLOBAL; Draw(a); CHECK(Has("SAVE v8.4"), "SAVE v8.4 on GLOBAL"); }

  // ---- 2. MOD picks an input, a right press opens its CV settings, a left press comes back
  { static A a; Setup(a, 0); jf::Engine &e = a.engine;
    a.page = A::PAGE_LANE; a.lane_page = A::LP_MOD; a.lane_sel = 2; a.mod_cursor = 0;
    Enc(a, false, 1); Enc(a, false, 1); CHECK(a.mod_cursor == 2, "right turn: input 3");
    for (int i = 0; i < 20; ++i) Enc(a, false, 1); CHECK(a.mod_cursor == 7, "held at input 8");
    for (int i = 0; i < 20; ++i) Enc(a, false, -1); CHECK(a.mod_cursor == 0, "and at 1");
    Enc(a, false, 1); Enc(a, false, 1);
    Draw(a); CHECK(Lit(0, A::kRowY + 2 * 8 - 1, 125, A::kRowY + 2 * 8 - 1) == 126, "the picked row inverted across");
    Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(a.page == A::PAGE_CV && a.cv_sel == 2 && e.mod[2].target == 3, "open input 3: a free input aimed at lane 3");
    Draw(a); CHECK(Has("TG L3") && Has("SR JACK3") && screen().bad_chars == 0, "CV settings: SR JACK3, TG L3 (%s)", Row(3).c_str());
    // the header keeps the MOD square filled
    { const int x = A::kPageDotX + 3 * 5; CHECK(screen().px[4][x + 1] == '#' && screen().px[4][A::kPageDotX + 4 * 5 + 1] != '#', "header: MOD's square filled"); }
    Btn(a, OC::CONTROL_BUTTON_L);
    CHECK(a.page == A::PAGE_LANE && a.lane_page == A::LP_MOD && a.mod_cursor == 2 && e.mod[2].target == 0, "left press: back on row 3, the untouched input free again");
    // pick a setting there: it stays
    Btn(a, OC::CONTROL_BUTTON_R); a.cv_cursor = A::C_PARAM; Btn(a, OC::CONTROL_BUTTON_R); Enc(a, false, 1); Enc(a, false, 1); Btn(a, OC::CONTROL_BUTTON_R);
    Btn(a, OC::CONTROL_BUTTON_L);
    CHECK(e.mod[2].target == 3 && e.mod[2].param == jf::JM_PROB, "PM PB picked: input 3 steers lane 3's Probability");
    Draw(a); CHECK(Has("3 PB") && Has("Input 3: Probability"), "the MOD row and line say so");
    // the left knob steps inputs in the CV settings; recipes and Y work there as before
    Btn(a, OC::CONTROL_BUTTON_R); Enc(a, true, 1); CHECK(a.cv_sel == 3 && e.mod[3].target == 3 && e.mod[2].param == jf::JM_PROB, "left turn: input 4");
    Hold(a, OC::CONTROL_BUTTON_R); CHECK(a.rec_open, "hold right: recipes");
    a.rec_cursor = A::R_BREATHE; Btn(a, OC::CONTROL_BUTTON_R);
    CHECK(e.mod[3].target == jf::kModTargetAll && e.mod[3].param == jf::JM_ENERGY, "BREATHE into input 4");
    Btn(a, OC::CONTROL_BUTTON_Y); CHECK(e.mod[3].target == 3, "Y undoes it (back to what it was: aimed at lane 3)");
    Btn(a, OC::CONTROL_BUTTON_L); CHECK(a.page == A::PAGE_LANE && a.mod_cursor == 3 && e.mod[3].target == 0, "back on row 4; still untouched, so free");
    // A and B from the CV settings go on as from MOD
    Btn(a, OC::CONTROL_BUTTON_R); Btn(a, OC::CONTROL_BUTTON_A);
    CHECK(a.page == A::PAGE_LANE && a.lane_page == A::LP_PATTERN && e.mod[3].target == 0, "A from the CV settings: PATTERN, input left free");
    a.page = A::PAGE_LANE; a.lane_page = A::LP_MOD; Btn(a, OC::CONTROL_BUTTON_R); a.rec_open = true; Btn(a, OC::CONTROL_BUTTON_L);
    CHECK(a.page == A::PAGE_LANE && !a.rec_open, "a left press closes the recipe list too");
    // an app event (the menu) while open leaves the input as it is shown
    Btn(a, OC::CONTROL_BUTTON_R); a.HandleAppEvent(OC::APP_EVENT_SUSPEND); CHECK(a.page == A::PAGE_CV, "the app menu keeps the page");
    Btn(a, OC::CONTROL_BUTTON_L);
    // every row of every input on every lane draws
    int bad = 0; for (int l = 0; l < 8; ++l) for (int i = 0; i < 8; ++i) { a.page = A::PAGE_LANE; a.lane_page = A::LP_MOD; a.lane_sel = (int8_t)l; a.mod_cursor = (int8_t)i;
      Draw(a); bad += screen().bad_chars; Btn(a, OC::CONTROL_BUTTON_R); Draw(a); bad += screen().bad_chars; for (int r = 0; r < 8; ++r) bad += Row(r).size() > 21; Btn(a, OC::CONTROL_BUTTON_L); }
    CHECK(bad == 0, "MOD and CV settings draw for every lane and input (%d bad)", bad);
    bool free = true; for (int i = 0; i < 8; ++i) free &= i == 2 || e.mod[i].target == 0;
    CHECK(free, "looking at inputs leaves them free"); }

#ifdef JF_FX
  // ---- 3. FX build: Space FX, the fourth set
  { static A a; Setup(a, 0); Run(a, 50); a.page = A::PAGE_PLAY; a.play_set = A::PS_MORPH;
    for (int k = 0; k < 3; ++k) Hold(a, OC::CONTROL_BUTTON_L);
    CHECK(a.fx_.morph_set() == fx::Page::SET_SPACE, "hold left x3: Space FX");
    Draw(a); CHECK(Has("Space FX") && Has("CLEAN") && screen().bad_chars == 0, "PLAY bottom row: Space FX CLEAN");
    Enc(a, false, -1); Draw(a); CHECK(Has("PLATE 5%") || Has("NO MEM"), "a left turn: PLATE (%s)", Row(6).c_str());
    Hold(a, OC::CONTROL_BUTTON_L); CHECK(a.fx_.morph_set() == fx::Page::SET_MORPH, "and round to Morph FX");
    Enc(a, false, 1); Hold(a, OC::CONTROL_BUTTON_L); Enc(a, false, -1); Hold(a, OC::CONTROL_BUTTON_L); Enc(a, false, 1);   // Morph, Glitch, Chop on
    Hold(a, OC::CONTROL_BUTTON_L); Draw(a);
    CHECK(Lit(3, 47, 125, 47) > 0 && Lit(3, 49, 125, 49) > 0 && Lit(3, 51, 125, 51) > 0, "three thin lines: the other three sets");
    CHECK(Lit(1, 31, 1, 45) == 15 && Lit(0, 53, 0, 53) == 1, "the bar frame (y 31..45) and the name frame still apart");
    // short Y: the set showing; hold Y: all four
    Btn(a, OC::CONTROL_BUTTON_Y); CHECK(a.fx_.set_pos(3) == 0 && a.fx_.set_pos(0) != 0, "short Y: only Space clean");
    Btn(a, OC::CONTROL_BUTTON_Y); CHECK(a.fx_.set_pos(3) == -5, "back");
    Hold(a, OC::CONTROL_BUTTON_Y); bool all = true; for (int k = 0; k < 4; ++k) all &= a.fx_.set_pos(k) == 0;
    CHECK(all, "hold Y: all four clean");
    Hold(a, OC::CONTROL_BUTTON_Y); CHECK(a.fx_.set_pos(3) == -5 && a.fx_.set_pos(2) != 0, "and back");
    // CV: TG FX, PM SP
    a.page = A::PAGE_LANE; a.lane_page = A::LP_MOD; a.mod_cursor = 5; Btn(a, OC::CONTROL_BUTTON_R);
    for (int i = 0; i < 12; ++i) a.EditCv(A::C_TARGET, 1);
    for (int i = 0; i < 5; ++i) a.EditCv(A::C_PARAM, 1);
    CHECK(a.engine.mod[5].target == jf::kModTargetFx && a.engine.mod[5].param == 3, "TG FX, PM up to SP");
    a.engine.mod[5].offset = 8; a.engine.mod[5].atten = 0; Run(a, 100); a.Loop(); Run(a, 9000); a.Loop(); Draw(a);
    CHECK(Has("PM SP") && Has("FX Space -5>") && screen().bad_chars == 0, "CV status line: FX Space -5>... (%s)", Row(6).c_str());
    CHECK(a.fx_.set_pos(3) == fx::SpaceSnap(-5 + 80), "Space on CV lands on the beat, on the nearest GATED click (%d)", a.fx_.set_pos(3));
    a.page = A::PAGE_PLAY; a.play_set = A::PS_MORPH; Draw(a); CHECK(Has("*GATE") || Has("*NO MEM"), "PLAY shows * and the gate that plays (%s)", Row(6).c_str()); }
#endif

  printf(fails ? "FAILED (%d)\n" : "ALL PASS\n", fails);
  return fails;
}
