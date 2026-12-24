// Copyright (c) 2026 nodgnal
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

// Pond: a generative rain-pond for Ornament & Crime / Phazerville (Hemisphere).
//
// Clouds drift across the sky and rain on a pond. Each raindrop that lands makes a ripple and
// plays a note: where it lands (left to right) picks the note from a scale, and the water depth
// under it can shift the octave. Raindrops that hit a plant fire an accent. A fish swims and now and
// then jumps out of the water (trigger + CV). The sun (major) and moon (minor) choose the scale.
//
// trigger input 1: make a raindrop (or, with Qnt on, the clock that raindrops wait for)    trigger input 2: make the fish jump
// CV 1 / CV 2: assignable (Time, Rain, Wind, Jump, Cpos = slide every cloud sideways)
// Out 1 / Out 2: assignable (pitch, drop, plant, fish, fish CV, cloud cover CV)
//
// The simulation runs at about 30 steps a second inside Controller (cheap integer maths only).
// Everything else (drawing, menus, saving) lives in flash (FLASHMEM) to save RAM1.
//
// The drawing is done on a 128x64 "scene". Full screen draws it 1:1. The normal half screen
// draws it at half size above two parameter rows.

// Depth of the pond floor under each column (water line + this = floor row). 9..15.
static const uint8_t kPondFloor[128] PROGMEM = {
  9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 10, 10, 10, 10, 10, 10, 10, 11, 11, 11, 11, 11, 11, 12, 12, 12, 12, 12, 12, 13,
  13, 13, 13, 13, 13, 13, 14, 14, 14, 14, 14, 14, 14, 14, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
  15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 14, 14, 14, 14, 14, 14, 14, 14, 13, 13, 13, 13, 13, 13,
  13, 12, 12, 12, 12, 12, 12, 11, 11, 11, 11, 11, 11, 10, 10, 10, 10, 10, 10, 10, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9
};

// Time speed in 1/16ths (16 = x1.0) and its label
static const uint8_t kPondSpeed[16] PROGMEM = { 2, 3, 4, 6, 8, 10, 12, 16, 20, 24, 32, 40, 48, 64, 80, 96 };
static const char *const kPondSpeedLbl[16] PROGMEM = {
  "x.12", "x.19", "x.25", "x.38", "x.5", "x.62", "x.75", "x1.0",
  "x1.2", "x1.5", "x2.0", "x2.5", "x3.0", "x4.0", "x5.0", "x6.0"
};

// Moods: scale for the sun (major-ish) and for the moon (minor-ish), as indices into the
// firmware scale list (6 Ionian, 11 Aeolian, 15/16 Pentatonic maj/min, 9 Lydian, 8 Phrygian,
// 10 Mixolydian, 7 Dorian, 13/14 Blues maj/min).
static const uint8_t kPondMood[5][2] PROGMEM = { {6, 11}, {15, 16}, {9, 8}, {10, 7}, {13, 14} };
static const char *const kPondMoodLbl[5] PROGMEM = { "Maj", "Pent", "Lyd", "Mix", "Blue" };

// The settings live on five pages. The first row of every page is "Page": turn the encoder there to pick a page,
// press to go into it. Play: what you touch while performing. Mix: phrase, latch and clouds. Tone: set and forget.
// Jack: what the jacks do. Fine: the small adjustments.
static const char *const kPondLabel[32] PROGMEM = {
  "Rain", "Wind", "Sway", "SwLen", "Tight", "Sets", "Swng", "Hold", "Latch", "Scene",
  "Phrs", "Cld", "Pick", "Pos",
  "Time", "Mood", "Root", "Rng", "Oct", "Deep", "Jump", "Sky",
  "Out1", "Out2", "CV1", "CV2", "Sync", "Qnt",
  "Feel", "Amt", "Rot", "Page"
};
static const char *const kPondGroupLbl[5] PROGMEM = { "Play", "Mix", "Tone", "Jack", "Fine" };
// Feel: how the notes are timed. Free: notes sound when the drop lands (ambient). Grid: notes wait for the next
// step on the clock grid, and a step with no new drop stays quiet (tight and rhythmic, with rests). Even: steady
// pulses on the grid; a step with no new drop repeats the last note. Brk: the same, but on a Euclidean pattern.
// The clock on trigger input 1 steps through 16 steps (a bar of 16ths). Rain decides how often the pitch changes.
static const char *const kPondFeelLbl[4] PROGMEM = { "Free", "Grid", "Even", "Brk" };
static const char *const kPondDivLbl[4] PROGMEM = { "/1", "/2", "/4", "/8" };
// Latch: trigger input 2 freezes the last 8 notes into a loop. Tog: each pulse latches or releases.
// Fish: a pulse latches, and the next fish jump (or another pulse) releases.
static const char *const kPondLatchLbl[3] PROGMEM = { "Off", "Tog", "Fish" };
// Sway: the clouds swing left and right in a cycle locked to the clock (what a wind that blows both ways does),
// so the notes climb and fall in a repeating figure. Sway reads Off, S1..S5 (smooth, a sine slide) or
// H1..H5 (hop: the clouds jump between two places); the number is how far they swing: 6, 12, 18, 24 or 30 pixels each way.
// SwLen is the clocks on trigger input 1 for one full swing there and back.
static const uint8_t kPondSwayLen[6] PROGMEM = { 2, 4, 8, 16, 32, 64 };
// Phrase: clocks on trigger input 1 between scene changes (0 = by hand only)
static const uint8_t kPondPhrase[5] PROGMEM = { 0, 8, 16, 32, 64 };

// Cloud sets: the notes each cloud may play, as a mask of semitones above the root (bit n = n semitones).
// Cloud 1: root and 5th. Cloud 2: 3rds and 7ths. Cloud 3: the colour notes (2nd, 4th, 6th and friends).
// Together they are the whole scale, so three clouds make a chord with some colour.
static const uint16_t kPondSet[3] PROGMEM = {
  (1u << 0) | (1u << 7),
  (1u << 3) | (1u << 4) | (1u << 10) | (1u << 11),
  (1u << 1) | (1u << 2) | (1u << 5) | (1u << 6) | (1u << 8) | (1u << 9)
};
// Tight: chance (percent) that a landing note is pulled to the nearest chord tone (root, 3rd, 5th)
static const uint8_t kPondTightPct[5] PROGMEM = { 0, 25, 50, 75, 100 };
static const char *const kPondTightLbl[5] PROGMEM = { "Off", "25%", "50%", "75%", "Max" };
// Swing: how late every second trigger input 1 clock is let out, as a percent of the clock period
static const uint8_t kPondSwingPct[4] PROGMEM = { 0, 17, 33, 50 };
static const char *const kPondSwingLbl[4] PROGMEM = { "Off", "17%", "33%", "50%" };
// Hold: how long Drop and Plant gates stay high, as a percent of the clock period (0 = short trigger)
static const uint8_t kPondHoldPct[3] PROGMEM = { 0, 50, 90 };
static const char *const kPondHoldLbl[3] PROGMEM = { "Trig", "50%", "90%" };
static const char *const kPondSkyLbl[3] PROGMEM = { "Sun", "Moon", "Cyc" };
static const char *const kPondOutLbl[6] PROGMEM = { "Ptch", "Drop", "Plnt", "Fish", "FshV", "Cld" };
static const char *const kPondCvLbl[6] PROGMEM = { "Off", "Time", "Rain", "Wind", "Jump", "Cpos" };
static const char *const kPondRootLbl[12] PROGMEM = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

// Clouds: width, height of the base line, drift speed per wind step (1/256 px per unit)
static const uint8_t kPondCloudW[3] PROGMEM = { 34, 22, 28 };
static const uint8_t kPondCloudY[3] PROGMEM = { 30, 24, 28 };
static const uint8_t kPondCloudV[3] PROGMEM = { 13, 10, 11 };
// Plants: x, top row, sway phase (tenths), kind (0 frond, 1 lily, 2 weed), hit radius
static const uint8_t kPondPlantX[5] PROGMEM = { 12, 36, 64, 90, 112 };
static const uint8_t kPondPlantTop[5] PROGMEM = { 30, 38, 52, 34, 40 };
static const uint8_t kPondPlantPh[5] PROGMEM = { 0, 14, 5, 23, 9 };
static const uint8_t kPondPlantKind[5] PROGMEM = { 0, 1, 2, 0, 1 };
static const uint8_t kPondPlantR[5] PROGMEM = { 5, 8, 6, 5, 8 };
// Fish sprites, 13 wide x 5 tall, nose on the left, two tail positions
static const char *const kPondFishA[5] PROGMEM = { "...####......", ".########..#.", "##.#######.##", ".########..#.", "...####......" };
static const char *const kPondFishB[5] PROGMEM = { "...####....##", ".########..#.", "##.#######...", ".########..#.", "...####....##" };
// Stars (night): x, y
static const uint8_t kPondStar[10][2] PROGMEM = {
  {10, 20}, {26, 28}, {44, 18}, {58, 26}, {72, 17}, {88, 27}, {101, 19}, {118, 25}, {34, 22}, {82, 22}
};

class Pond : public HemisphereApplet {
public:
  enum PondCursor {
    // Play
    C_RAIN, C_WIND, C_SWAY, C_SWLEN, C_TIGHT, C_SETS, C_SWING, C_HOLD, C_LATCH, C_SCENE,
    // Mix
    C_PHRASE, C_CLOUDS, C_PICK, C_CPOS,
    // Sound
    C_TIME, C_MOOD, C_ROOT, C_RANGE, C_OCT, C_DEEP, C_JUMP, C_SKY,
    // Patch
    C_OUT1, C_OUT2, C_CV1, C_CV2, C_SYNC, C_QNT,
    // Feel (new), and the page row
    C_FEEL, C_AMT, C_ROT, C_PAGE,
    MAX_CURSOR = C_PAGE
  };
  enum PondFeel { F_FREE, F_GRID, F_EVEN, F_BREAK };
  static constexpr int kPages = 5;
  enum PondSky { SKY_SUN, SKY_MOON, SKY_CYCLE };
  enum PondOut { O_PITCH, O_DROP, O_PLANT, O_FISH, O_FISHCV, O_CLOUDCV, O_LAST = O_CLOUDCV };
  enum PondCv { CV_OFF, CV_TIME, CV_RAIN, CV_WIND, CV_JUMP, CV_CPOS, CV_LAST = CV_CPOS };

  // scene geometry (logical 128x64 canvas)
  static constexpr int kWater = 44;  // water line row
  static constexpr int kTop = 14;    // nothing is drawn above this row (header / readout strip)
  static constexpr int kTickDiv = 555; // Controller ticks per simulation step (about 33 ms)
  static constexpr int kMaxDrops = 12;
  static constexpr int kMaxRipples = 10;
  static constexpr int kJumpLen = 22; // units of simulated time a jump lasts

  const char *applet_name() { return "Pond"; }
  const uint8_t *applet_icon() { return PhzIcons::speaker; }

  void Start();
  void View();
  void DrawFullScreen() override;
  void OnEncoderMove(int direction);
  void OnButtonPress() { if (cursor == C_PAGE) { row_i = 1; SyncCursor(); ResetCursor(); } else CursorToggle(); }
  uint64_t OnDataRequest();
  void OnDataReceive(uint64_t data);

  void Controller() {
    if (swing_wait && --swing_wait == 0) FireClock();  // a swung clock whose wait is over
    sway_ph += sway_inc;
    if (Clock(0)) {
      SwayClock();
      if (swing_wait) { swing_wait = 0; FireClock(); }  // a late one still waiting goes out now
      StepPhrase();
      fire_step = clk_step;                              // which of the 16 steps this clock is
      clk_step = (clk_step + 1) & 15;
      const uint32_t per = ClockCycleTicks(0);
      const bool late = (beat++ & 1) && swing_i && per;  // every second clock is the "off" beat
      if (late) { swing_wait = (per * kPondSwingPct[swing_i]) / 100; if (!swing_wait) swing_wait = 1; }
      else FireClock();
    }
    if (Clock(1)) OnTrigger2();

    if (++tick >= kTickDiv) {
      tick = 0;
      UpdateMods();
      Step(StepSize());
    }

    ForEachChannel(ch) {
      switch (out_src[ch]) {
      case O_PITCH: Out(ch, last_pitch); break;
      case O_DROP: if (trig_drop) ClockOut(ch, HoldTicks()); break;
      case O_PLANT: if (trig_plant) ClockOut(ch, HoldTicks()); break;
      case O_FISH: if (trig_fish) ClockOut(ch); break;
      case O_FISHCV: Out(ch, (fish_h * jump_m * 256) / 10); break;
      case O_CLOUDCV: Out(ch, cloud_cv); break;
      }
    }
    trig_drop = trig_plant = trig_fish = false;
  }

protected:
  void SetHelp();

private:
  // what a trigger input 1 clock does: let the held note out (Qnt on) or drop a drop by hand
  void FireClock() {
    if (feel_i) { RhythmFire(); return; }
    if (qnt_on && latched) StepLoop();   // latched: every clock plays the next note of the loop
    else if (qnt_on) ReleasePending();
    else ManualDrop();
  }
  // ---- Feel: Grid, Even and Brk play on a 16 step pattern counted in trigger input 1 clocks ----
  // Grid and Even: every 1st, 2nd, 4th or 8th step (Amt), moved along by Rot.
  // Brk: Amt+1 hits spread as evenly as possible over the 16 steps (a Euclidean pattern), turned by Rot.
  bool RhythmHit(int step) const {
    const int st = (step + rot_i) & 15;
    if (feel_i == F_BREAK) { const int k = Clamp(amt_i, 0, 14) + 1; return ((st * k) & 15) < k; }
    return (st & ((1 << Clamp(amt_i, 0, 3)) - 1)) == 0;
  }
  void RhythmFire() {
    if (!RhythmHit(fire_step)) return;
    if (latched) { StepLoop(); return; }
    if (pend_note) { ReleasePending(); return; }          // a drop has landed since the last hit: a new note
    if (feel_i != F_GRID && hist_count) {                 // Even and Brk keep time: repeat the last note
      trig_drop = true;
      PushHist(last_pitch, false);
    }                                                     // Grid: no new drop, a rest
  }
  int AmtMax() const { return feel_i == F_BREAK ? 14 : 3; }
  // ---- latch: the last 8 notes played become a loop ----
  void PushHist(int pitch, bool plant) {
    hist_pitch[hist_head] = pitch;
    hist_plant[hist_head] = plant;
    hist_head = (hist_head + 1) & 7;
    if (hist_count < 8) ++hist_count;
  }
  void StepLoop() {
    if (!loop_n) return;
    last_pitch = loop_pitch[loop_pos];
    trig_drop = true;
    if (loop_plant[loop_pos]) trig_plant = true;
    loop_pos = (loop_pos + 1) % loop_n;
  }
  void SetLatch(bool on) {
    if (on == latched) return;
    latched = on;
    pend_note = pend_plant = false;
    if (!on) return;
    loop_n = hist_count;
    for (int k = 0; k < loop_n; ++k) {
      const int idx = (hist_head - loop_n + k) & 7;   // oldest first
      loop_pitch[k] = hist_pitch[idx];
      loop_plant[k] = hist_plant[idx];
    }
    loop_pos = 0;
  }
  // trigger input 2: a fish jump, or the latch, depending on the Latch setting
  void OnTrigger2() {
    if (latch_i == 0) ForceJump();
    else if (latch_i == 1) SetLatch(!latched);
    else if (!latched) SetLatch(true);
    else ForceJump();                                   // Fish: a jump lets the loop go (StartJump)
  }
  // ---- scenes: four banks of the Play settings and the cloud places ----
  struct Scene { uint8_t rain, wind, tight, sets, swing, hold, feel, amt, rot; int32_t cx[3]; };
  Scene Capture() const {
    Scene c = { rain_i, wind_i, tight_i, sets_on, swing_i, hold_i, feel_i, amt_i, rot_i, { cloud_x[0], cloud_x[1], cloud_x[2] } };
    return c;
  }
  void Recall(const Scene &c) {
    rain_i = c.rain; wind_i = c.wind; tight_i = c.tight; sets_on = c.sets; swing_i = c.swing; hold_i = c.hold;
    feel_i = c.feel; amt_i = c.amt; rot_i = c.rot;
    for (int k = 0; k < 3; ++k) cloud_x[k] = c.cx[k];
    swing_wait = 0;
  }
  // 0 = scenes off, 1..4 = that scene. Leaving a scene keeps what you changed in it.
  void SetScene(int n) {
    n = Clamp(n, 0, 4);
    if (n == scene_i) return;
    if (scene_i == 0) { const Scene c = Capture(); for (int k = 0; k < 4; ++k) scenes[k] = c; }
    else scenes[scene_i - 1] = Capture();
    scene_i = n;
    if (n) Recall(scenes[n - 1]);
    phrase_ctr = 0;
  }
  void StepPhrase() {
    if (!scene_i || !phrase_i) return;
    if (++phrase_ctr >= kPondPhrase[phrase_i]) SetScene(scene_i % 4 + 1);
  }
  // gate length for Drop and Plant outputs
  int HoldTicks() const {
    if (!hold_i) return 100;
    uint32_t per = ClockCycleTicks(0);
    if (!per) per = 8333; // no clock yet: assume 120 BPM
    const uint32_t t = (per * kPondHoldPct[hold_i]) / 100;
    return t < 100 ? 100 : (t > 200000 ? 200000 : int(t));
  }

  // Page select: row_i 0 is the Page row, 1.. are the rows of page_i. cursor is the setting that row stands for.
  int row_i = 0;
  uint8_t page_i = 0;
  int cursor = C_PAGE;
  static int PageRows(int pg) { static const uint8_t n[kPages] = {7, 5, 8, 6, 5}; return n[pg]; }
  static int PageRow(int pg, int i) {   // the setting at row i (0-based, after the Page row) of page pg
    static const uint8_t t[kPages][8] = {
      {C_FEEL, C_AMT, C_ROT, C_RAIN, C_WIND, C_SWAY, C_SCENE, 0},
      {C_PHRASE, C_CLOUDS, C_PICK, C_CPOS, C_LATCH, 0, 0, 0},
      {C_TIME, C_MOOD, C_ROOT, C_RANGE, C_OCT, C_DEEP, C_JUMP, C_SKY},
      {C_OUT1, C_OUT2, C_CV1, C_CV2, C_SYNC, C_QNT, 0, 0},
      {C_TIGHT, C_SETS, C_SWING, C_HOLD, C_SWLEN, 0, 0, 0}
    };
    return t[pg][i];
  }
  void SyncCursor() {
    row_i = Clamp(row_i, 0, PageRows(page_i));
    cursor = row_i ? PageRow(page_i, row_i - 1) : int(C_PAGE);
  }

  // ---- saved settings (see OnDataRequest) ----
  uint8_t time_i = 7;    // index into kPondSpeed
  uint8_t rain_i = 4;    // 0..9
  uint8_t wind_i = 6;    // 0..10 -> -5..+5
  uint8_t clouds_n = 2;  // 0..3
  uint8_t sky_mode = SKY_CYCLE;
  uint8_t mood = 1;      // 0..4 (starts on the pentatonic pair: hard to play a wrong note)
  uint8_t tight_i = 2;   // 0..4: how often a note is pulled to a chord tone (see kPondTightPct)
  uint8_t root = 0;      // 0..11
  uint8_t range_i = 1;   // 0..3 -> 1..4 octaves across the pond
  uint8_t base_oct = 1;  // 0..4 volts for the lowest note
  uint8_t deep_i = 1;    // 0..2: octaves added per step of shallower water
  uint8_t jump_i = 5;    // 0..10: fish CV size (10 = 5 V)
  uint8_t out_src[2] = {O_PITCH, O_DROP};
  uint8_t cv_tgt[2] = {CV_OFF, CV_OFF};
  uint8_t sync_on = 0;
  uint8_t swing_i = 0;   // 0..3: how late every second clock is
  uint8_t hold_i = 0;    // 0..2: gate length of Drop/Plant
  uint8_t beat = 0;      // counts trigger input 1 clocks, odd ones swing
  uint32_t swing_wait = 0; // ticks left before a swung clock goes out (0 = none)
  uint8_t qnt_on = 0;    // 1: notes and triggers wait for the next trigger input 1 clock
  uint8_t sets_on = 0;   // 1: each cloud plays only its own set of notes (kPondSet)
  uint8_t pick_i = 0;    // which cloud the Pos setting moves (not saved)
  // performance state: not saved with the preset (all 64 bits are in use), they start Off
  uint8_t latch_i = 0;   // 0 Off, 1 Tog, 2 Fish
  uint8_t scene_i = 0;   // 0 off, 1..4
  uint8_t phrase_i = 0;  // 0 off, else index into kPondPhrase
  uint8_t phrase_ctr = 0;
  uint8_t sway_i = 0;    // 0 Off, 1..5 smooth, 6..10 hop; the depth is 1..5 either way
  uint8_t swlen_i = 2;   // index into kPondSwayLen
  uint8_t sway_clk = 0;  // clocks into the cycle
  uint32_t sway_ph = 0;  // phase of the cycle, 2^32 = one full swing
  uint32_t sway_inc = 0; // phase added every Controller tick (set from the clock period)
  int sway_px = 0;       // how far the sway has moved every cloud, in pixels
  // Feel (performance state like Sway: not saved with the preset)
  uint8_t feel_i = F_FREE;
  uint8_t amt_i = 2;     // Grid/Even: 0..3 = every 1st/2nd/4th/8th step. Brk: 0..14 = hits (1..15) in 16 steps
  uint8_t rot_i = 0;     // 0..15: moves the pattern along
  uint8_t clk_step = 0, fire_step = 0; // counts trigger input 1 clocks round the 16 steps
  bool latched = false;
  int32_t hist_pitch[8] = {}, loop_pitch[8] = {};
  bool hist_plant[8] = {}, loop_plant[8] = {};
  int last_n = -1;                 // the last note as a scale step, for Smooth
  uint8_t hist_head = 0, hist_count = 0, loop_n = 0, loop_pos = 0;
  Scene scenes[4] = {};

  // ---- values after CV modulation ----
  uint8_t time_m = 7, rain_m = 4, jump_m = 5;
  int8_t wind_m = 1;
  int cloud_off = 0;       // CV slide of all clouds, in pixels

  // ---- simulation state ----
  uint16_t tick = 0;
  uint32_t time_acc = 0;   // simulated time, 8.8 fixed point
  uint32_t sky_acc = 0;    // sun/moon cycle, 24 bits
  uint16_t sky_ph = 0;     // sky_acc >> 8: 0..65535
  int32_t cloud_x[3] = {22 << 16, 70 << 16, 108 << 16}; // centre, 16.16 (exact at any speed); all start on screen
  struct Drop { int16_t x; int32_t y; uint16_t vy; bool on; uint8_t src; }; // src: cloud 0..2, 3 = by hand   // y: 16.16, vy: 8.8 px per unit
  struct Ripple { int16_t x; uint32_t r; bool on; };            // r: 16.16
  Drop drops[kMaxDrops] = {};
  Ripple ripples[kMaxRipples] = {};
  uint8_t shake[5] = {0, 0, 0, 0, 0};
  // fish
  int32_t fish_x = 50 << 16;   // 16.16
  int8_t fish_dir = 1;
  int32_t fish_jump = -1;  // < 0: swimming, else time into the jump (8.8)
  uint32_t fish_next = 330u << 8;
  uint8_t fish_h = 0;      // current jump height in pixels, 0..30
  // outputs
  int last_pitch = 0;
  int cloud_cv = 0;
  bool trig_drop = false, trig_plant = false, trig_fish = false;
  int applied_scale = -1, applied_root = -1;
  bool pend_note = false, pend_plant = false; // landings waiting for the clock (Qnt on)
  int pend_pitch = 0;
  uint32_t rng = 1;

  bool full_ = false; // drawing the full-screen version?

  static int Clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

  uint32_t NextRand() {
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return rng;
  }

  // ---------------- simulation (runs in Controller: integer maths only) ----------------

  void UpdateMods() {
    time_m = time_i; rain_m = rain_i; jump_m = jump_i;
    wind_m = int8_t(wind_i) - 5;
    cloud_off = 0;
    ForEachChannel(ch) {
      const int c = cv_tgt[ch];
      if (c == CV_OFF) continue;
      switch (c) {
      case CV_TIME: time_m = Clamp(time_m + Proportion(DetentedIn(ch), HEMISPHERE_MAX_INPUT_CV, 8), 0, 15); break;
      case CV_RAIN: rain_m = Clamp(rain_m + Proportion(DetentedIn(ch), HEMISPHERE_MAX_INPUT_CV, 9), 0, 9); break;
      case CV_WIND: wind_m = Clamp(wind_m + Proportion(DetentedIn(ch), HEMISPHERE_MAX_INPUT_CV, 5), -5, 5); break;
      case CV_JUMP: jump_m = Clamp(jump_m + Proportion(DetentedIn(ch), HEMISPHERE_MAX_INPUT_CV, 10), 0, 10); break;
      case CV_CPOS: cloud_off = Clamp(cloud_off + Proportion(DetentedIn(ch), HEMISPHERE_MAX_INPUT_CV, 64), -64, 64); break;
      }
    }
    sway_px = SwayNow();
  }

  // ---- sway: the wind swings both ways in a cycle locked to the clock ----
  void SwayRate(uint32_t per) {
    const uint64_t len = kPondSwayLen[swlen_i];
    sway_inc = uint32_t(4294967296ull / (len * (per ? per : 8333u))); // no clock yet: assume 120 BPM
  }
  void SwayClock() {   // every trigger input 1 clock puts the phase back exactly on the beat
    const uint32_t len = kPondSwayLen[swlen_i];
    if (++sway_clk >= len) sway_clk = 0;
    sway_ph = uint32_t((uint64_t(sway_clk) << 32) / len);
    SwayRate(ClockCycleTicks(0));
  }
  // how far the sway has moved the clouds, in pixels. Smooth is a sine slide (centred on where the clouds are),
  // hop is a square wave (the clouds jump to one side, then the other).
  int SwayNow() const {
    if (!sway_i) return 0;
    const int amp = (sway_i > 5 ? sway_i - 5 : sway_i) * 6;
    const uint32_t ph = sway_ph >> 16;
    if (sway_i > 5) return ph < 32768u ? amp : -amp;
    // sin(2 pi ph) as the parabola 4u(1-|u|), u in Q15 (peaks at exactly 1)
    const int32_t u = int16_t(uint16_t(ph));
    const int32_t a = u < 0 ? -u : u;
    const int32_t c = (4 * a * (32768 - a)) >> 15;
    const int32_t v = u < 0 ? -c : c;
    return int((int32_t(amp) * v) / 32768);
  }

  // Simulated time per step in 8.8 units. At x1.0 (16/16) this is 120/256 of a unit,
  // which matches the animation the look was designed with (about 14 units a second).
  int StepSize() const {
    int dt = (kPondSpeed[time_m] * 15) / 2;
    if (sync_on) {
      uint32_t p = ClockCycleTicks(0);
      if (p == 0) p = 8333; // no clock yet: assume 120 BPM
      dt = int((uint32_t(dt) * 8333u) / p);
    }
    return Clamp(dt, 4, 1100);
  }

  bool IsDay() const {
    if (sky_mode == SKY_SUN) return true;
    if (sky_mode == SKY_MOON) return false;
    return sky_ph < 32768u;
  }

  void ApplyScale() {
    const int sc = kPondMood[mood][IsDay() ? 0 : 1];
    if (sc != applied_scale || root != applied_root) {
      QuantizerConfigure(0, sc);
      SetRootNote(0, root);
      applied_scale = sc;
      applied_root = root;
    }
  }

  void NewDrop(int x, int y, int src = 3) {
    for (int i = 0; i < kMaxDrops; ++i) {
      if (!drops[i].on) {
        drops[i].on = true;
        drops[i].src = uint8_t(src);
        drops[i].x = x;
        drops[i].y = int32_t(y) << 16;
        drops[i].vy = 333 + (NextRand() % 3) * 77; // 1.3, 1.6 or 1.9 px per unit
        return;
      }
    }
  }

  // where cloud i is on screen: its own position plus the CV slide, wrapped round the edges like the wind does
  int CloudCx(int i, bool with_sway = true) const {
    const int half = (kPondCloudW[i] >> 1) + 4;
    int cx = int(cloud_x[i] >> 16) + cloud_off + (with_sway ? sway_px : 0);
    if (cx < -half) cx += 128 + 2 * half;
    if (cx > 128 + half) cx -= 128 + 2 * half;
    return cx;
  }
  // the five places a cloud can be put: x = 8 + 28 * slot (slot 0..4)
  static int SlotOf(int x) { return Clamp((x - 8 + 14) / 28, 0, 4); }
  int HomeGrid(int i) const { return SlotOf(int(cloud_x[i] >> 16)); }
  int SelCloud() const { return Clamp(pick_i, 0, clouds_n > 0 ? clouds_n - 1 : 0); }

  void NewRipple(int x) {
    for (int i = 0; i < kMaxRipples; ++i) {
      if (!ripples[i].on) { ripples[i].on = true; ripples[i].x = x; ripples[i].r = 0; return; }
    }
  }

  // Qnt: let the held note and triggers out on the clock (several landings between clocks give one note, the last)
  void ReleasePending() {
    if (!pend_note) return;
    last_pitch = pend_pitch;
    trig_drop = true;
    if (pend_plant) trig_plant = true;
    PushHist(pend_pitch, pend_plant);
    pend_note = pend_plant = false;
  }

  // semitones above the root of scale degree k (k counts from the root, can run over the octave)
  int SemiOf(int k) {
    return (((QuantizerLookup(0, 64 + k) - QuantizerLookup(0, 64)) / 128) % 12 + 12) % 12;
  }

  // Sets: move note n to the nearest note that belongs to cloud src's set (looking up to four degrees either way)
  int ToSet(int n, int steps, int src) {
    const uint16_t mask = kPondSet[src];
    for (int d = 0; d <= 4; ++d) {
      for (int s = 0; s < 2; ++s) {
        const int k = s ? n + d : n - d;
        if (k < 0 || k >= steps) continue;
        if ((mask >> SemiOf(k)) & 1u) return k;
      }
    }
    return n;
  }

  // Tight: move note n (a scale degree counted from the root) to the nearest chord tone (root, minor/major 3rd, 5th),
  // looking up to two degrees either way. Notes that are already chord tones stay.
  int Tighten(int n, int steps) {
    if ((NextRand() % 100u) >= uint32_t(kPondTightPct[tight_i])) return n;
    for (int d = 0; d <= 2; ++d) {
      for (int s = 0; s < 2; ++s) {
        const int k = s ? n + d : n - d;
        if (k < 0 || k >= steps) continue;
        const int semi = SemiOf(k);
        if (semi == 0 || semi == 3 || semi == 4 || semi == 7) return k;
      }
    }
    return n;
  }

  // Smoother melodies: a leap of more than an octave from the last note is pulled in to an octave,
  // half of the time. Where a drop lands still decides the pitch; only the wildest jumps are calmed.
  int Smooth(int n, int per_oct) {
    if (last_n < 0) return n;
    const int lim = per_oct > 4 ? per_oct : 4;
    const int d = n - last_n;
    if (d > lim || d < -lim) {
      if (NextRand() & 1u) return last_n + (d > 0 ? lim : -lim);
    }
    return n;
  }

  void ManualDrop() { NewDrop(4 + int(NextRand() % 120u), kTop + 2); }

  void ForceJump() {
    if (fish_jump < 0) StartJump();
  }

  void StartJump() {
    fish_jump = 0;
    fish_next = time_acc + ((200u + (NextRand() % 300u)) << 8);
    trig_fish = true;
    if (latch_i == 2) SetLatch(false);              // Fish: a jump releases the latch
  }

  // A raindrop reached the water at column x
  void OnLand(int x, int src = 3) {
    x = Clamp(x, 0, 127);
    ApplyScale();
    const int n_oct = OC::Scales::GetScale(applied_scale).num_notes;
    const int steps = n_oct * (range_i + 1);
    int n = (x * steps) >> 7;
    n = Smooth(n, n_oct);                              // half of the big leaps are pulled in
    if (sets_on && src < 3) n = ToSet(n, steps, src); // a cloud plays its own notes
    else if (tight_i) n = Tighten(n, steps);
    last_n = n;
    const int depth = kPondFloor[x];
    const int band = ((depth - 9) * 3) / 7;               // 0 shallow .. 2 deep
    const int oct = base_oct + (2 - band) * deep_i;      // shallow water rings higher
    int pitch = QuantizerLookup(0, 64 + n + oct * n_oct);
    // keep it inside the output range by folding whole octaves (the note stays in key)
    while (pitch > HEMISPHERE_MAX_CV) pitch -= ONE_OCTAVE;
    while (pitch < 0) pitch += ONE_OCTAVE;
    bool plant_hit = false;
    for (int p = 0; p < 5; ++p) {
      if (abs(x - int(kPondPlantX[p])) <= kPondPlantR[p]) { plant_hit = true; shake[p] = 40; }
    }
    NewRipple(x);
    if (latched) {
      if (!qnt_on && !feel_i) StepLoop();      // latched, no clock: each landing plays the next loop note
    } else if (qnt_on || feel_i) {
      pend_pitch = pitch; pend_note = true;
      if (plant_hit) pend_plant = true;
    } else {
      last_pitch = pitch; trig_drop = true;
      if (plant_hit) trig_plant = true;
      PushHist(pitch, plant_hit);
    }
  }

  void Step(int dt) {
    time_acc += dt;
    sky_acc = (sky_acc + uint32_t(dt) * 32u) & 0xFFFFFFu; // a full day is 2048 units: about 2.5 minutes at x1.0
    sky_ph = uint16_t(sky_acc >> 8);

    // clouds drift with the wind and make rain
    int cover = 0;
    for (int i = 0; i < 3; ++i) {
      if (i >= clouds_n) continue;
      const int w = kPondCloudW[i];
      const int half = (w >> 1) + 4;
      cloud_x[i] += int32_t(wind_m) * kPondCloudV[i] * dt; // 16.16: no rounding, same speed both ways
      if (cloud_x[i] > int32_t(128 + half) * 65536) cloud_x[i] = int32_t(-half) * 65536;
      if (cloud_x[i] < int32_t(-half) * 65536) cloud_x[i] = int32_t(128 + half) * 65536;
      const int cx = CloudCx(i);
      const int lo = Clamp(cx - (w >> 1), 0, 128), hi = Clamp(cx + (w >> 1), 0, 128);
      cover += hi - lo;
      const uint32_t p = uint32_t(rain_m) * w * dt / 8u;
      if ((NextRand() & 0xFFFFu) < p) {
        const int x = cx - (w >> 1) + 3 + int(NextRand() % uint32_t(w - 6));
        if (x > 3 && x < 125) NewDrop(x, kPondCloudY[i] + 1, i);
      }
    }
    cloud_cv = Clamp(cover * 60, 0, 7680);

    // raindrops fall and land
    for (int i = 0; i < kMaxDrops; ++i) {
      if (!drops[i].on) continue;
      drops[i].y += int32_t(drops[i].vy) * dt;
      if ((drops[i].y >> 16) >= kWater) {
        drops[i].on = false;
        OnLand(drops[i].x, drops[i].src);
      }
    }

    // ripples spread
    for (int i = 0; i < kMaxRipples; ++i) {
      if (!ripples[i].on) continue;
      ripples[i].r += 56u * uint32_t(dt);
      if (ripples[i].r > (13u << 16)) ripples[i].on = false;
    }

    for (int p = 0; p < 5; ++p) if (shake[p]) --shake[p];

    // fish
    if (fish_jump < 0) {
      fish_x += int32_t(fish_dir) * 77 * dt;
      if (fish_x > (115 << 16)) fish_dir = -1;
      if (fish_x < (14 << 16)) fish_dir = 1;
      fish_h = 0;
      if (time_acc > fish_next) StartJump();
    } else {
      fish_jump += dt >> 1;
      fish_x += int32_t(fish_dir) * 128 * dt;
      if (fish_x > (122 << 16)) { fish_x = 122 << 16; fish_dir = -1; }
      if (fish_x < (6 << 16)) { fish_x = 6 << 16; fish_dir = 1; }
      const uint32_t uq = (uint32_t(fish_jump) << 16) / (uint32_t(kJumpLen) << 8);
      if (uq >= 65536u) {
        fish_jump = -1;
        fish_h = 0;
        NewRipple(int(fish_x >> 16));
      } else {
        fish_h = uint8_t(((120u * ((uq >> 4) * ((65536u - uq) >> 4))) + (1u << 23)) >> 24); // rounded: peak is 30
      }
    }
  }

  // ---------------- drawing helpers ----------------

  // plot one point of the 128x64 scene: 1:1 in full screen, half size in the normal view
  FLASHMEM void P(int lx, int ly) const {
    if (lx < 0 || lx > 127 || ly < kTop || ly > 63) return;
    if (full_) graphics.setPixel(lx, ly);
    else graphics.setPixel(gfx_offset + (lx >> 1), kTop + ((ly - kTop) >> 1));
  }
  FLASHMEM void ClearCol(int lx, int ly0, int ly1) const {
    for (int y = ly0; y <= ly1; ++y) {
      if (lx < 0 || lx > 127 || y < kTop || y > 63) continue;
      if (full_) graphics.clearRect(lx, y, 1, 1);
      else graphics.clearRect(gfx_offset + (lx >> 1), kTop + ((y - kTop) >> 1), 1, 1);
    }
  }
  FLASHMEM void L(int x0, int y0, int x1, int y1) const {
    int dx = abs(x1 - x0), dy = abs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx - dy;
    for (int guard = 0; guard < 300; ++guard) {
      P(x0, y0);
      if (x0 == x1 && y0 == y1) break;
      const int e2 = 2 * e;
      if (e2 > -dy) { e -= dy; x0 += sx; }
      if (e2 < dx) { e += dx; y0 += sy; }
    }
  }
  void Ellipse(int cx, int cy, int rx, int ry, bool gap) const;
  void DrawScene() const;
  void DrawSky() const;
  void DrawCloud(int i) const;
  void DrawPlant(int i) const;
  void DrawFish() const;
  void ValueStr(int c, char *buf) const;
  void DrawRows() const;
};

// ---------------------------------------------------------------------------------------

FLASHMEM void Pond::Start() {
  rng = micros() | 1u;
  applied_scale = -1;
  applied_root = -1;
  fish_next = time_acc + (330u << 8);
  SwayRate(0);
}

FLASHMEM void Pond::SetHelp() {
  //                    "-------" <-- Label size guide
  help[HELP_DIGITAL1] = (qnt_on || feel_i) ? "Clock" : "Drop";
  help[HELP_DIGITAL2] = latch_i ? "Latch" : "Jump";
  help[HELP_CV1]      = kPondCvLbl[cv_tgt[0]];
  help[HELP_CV2]      = kPondCvLbl[cv_tgt[1]];
  help[HELP_OUT1]     = kPondOutLbl[out_src[0]];
  help[HELP_OUT2]     = kPondOutLbl[out_src[1]];
  help[HELP_EXTRA1]   = "Enc: Select/Edit";
  help[HELP_EXTRA2]   = "     Parameters";
}

FLASHMEM void Pond::OnEncoderMove(int direction) {
  if (!EditMode()) {
    if (row_i == 0) {                                   // on the Page row the encoder picks the page
      page_i = Clamp(page_i + direction, 0, kPages - 1);
      ResetCursor();
    } else {
      MoveCursor(row_i, direction, PageRows(page_i));   // runs past the last row back to the Page row
    }
    SyncCursor();
    return;
  }
  switch (cursor) {
  case C_TIME: time_i = Clamp(time_i + direction, 0, 15); break;
  case C_RAIN: rain_i = Clamp(rain_i + direction, 0, 9); break;
  case C_WIND: wind_i = Clamp(wind_i + direction, 0, 10); break;
  case C_SWAY: sway_i = Clamp(sway_i + direction, 0, 10); break;
  case C_SWLEN: swlen_i = Clamp(swlen_i + direction, 0, 5); sway_clk = 0; SwayRate(ClockCycleTicks(0)); break;
  case C_CLOUDS: clouds_n = Clamp(clouds_n + direction, 0, 3); break;
  case C_SKY: sky_mode = Clamp(sky_mode + direction, 0, SKY_CYCLE); break;
  case C_MOOD: mood = Clamp(mood + direction, 0, 4); break;
  case C_PICK: pick_i = Clamp(pick_i + direction, 0, 2); break;
  case C_CPOS:
    if (clouds_n > 0) {
      const int sel = SelCloud();
      const int g = Clamp(SlotOf(CloudCx(sel, false)) + direction, 0, 4); // Pos works on the cloud's own place, not where the sway has it right now
      cloud_x[sel] = int32_t(8 + g * 28 - cloud_off) * 65536;
    }
    break;
  case C_SETS: sets_on = sets_on ? 0 : 1; break;
  case C_LATCH: latch_i = Clamp(latch_i + direction, 0, 2); if (!latch_i) SetLatch(false); break;
  case C_SCENE: SetScene(scene_i + direction); break;
  case C_PHRASE: phrase_i = Clamp(phrase_i + direction, 0, 4); phrase_ctr = 0; break;
  case C_TIGHT: tight_i = Clamp(tight_i + direction, 0, 4); break;
  case C_FEEL: feel_i = Clamp(feel_i + direction, 0, 3); if (feel_i) amt_i = Clamp(amt_i, 0, AmtMax()); pend_note = pend_plant = false; break;
  case C_AMT: if (feel_i) amt_i = Clamp(amt_i + direction, 0, AmtMax()); break;
  case C_ROT: if (feel_i) rot_i = Clamp(rot_i + direction, 0, 15); break;
  case C_ROOT: root = Clamp(root + direction, 0, 11); break;
  case C_RANGE: range_i = Clamp(range_i + direction, 0, 3); break;
  case C_OCT: base_oct = Clamp(base_oct + direction, 0, 4); break;
  case C_DEEP: deep_i = Clamp(deep_i + direction, 0, 2); break;
  case C_JUMP: jump_i = Clamp(jump_i + direction, 0, 10); break;
  case C_OUT1: out_src[0] = Clamp(out_src[0] + direction, 0, O_LAST); break;
  case C_OUT2: out_src[1] = Clamp(out_src[1] + direction, 0, O_LAST); break;
  case C_CV1: cv_tgt[0] = Clamp(cv_tgt[0] + direction, 0, CV_LAST); break;
  case C_CV2: cv_tgt[1] = Clamp(cv_tgt[1] + direction, 0, CV_LAST); break;
  case C_SYNC: sync_on = sync_on ? 0 : 1; break;
  case C_QNT: qnt_on = qnt_on ? 0 : 1; pend_note = pend_plant = false; break;
  case C_SWING: swing_i = Clamp(swing_i + direction, 0, 3); swing_wait = 0; break;
  case C_HOLD: hold_i = Clamp(hold_i + direction, 0, 2); break;
  }
}

// All 64 bits are used (bits 51..63: see below).
FLASHMEM uint64_t Pond::OnDataRequest() {
  uint64_t data = 0;
  Pack(data, PackLocation{0, 4}, time_i);
  Pack(data, PackLocation{4, 4}, rain_i);
  Pack(data, PackLocation{8, 4}, wind_i);
  Pack(data, PackLocation{12, 2}, clouds_n);
  Pack(data, PackLocation{14, 2}, sky_mode);
  Pack(data, PackLocation{16, 3}, mood);
  Pack(data, PackLocation{19, 4}, root);
  Pack(data, PackLocation{23, 2}, range_i);
  Pack(data, PackLocation{25, 3}, base_oct);
  Pack(data, PackLocation{28, 2}, deep_i);
  Pack(data, PackLocation{30, 4}, jump_i);
  Pack(data, PackLocation{34, 3}, out_src[0]);
  Pack(data, PackLocation{37, 3}, out_src[1]);
  Pack(data, PackLocation{40, 3}, cv_tgt[0]);
  Pack(data, PackLocation{43, 3}, cv_tgt[1]);
  Pack(data, PackLocation{46, 1}, sync_on);
  Pack(data, PackLocation{47, 3}, tight_i);
  Pack(data, PackLocation{50, 1}, qnt_on);
  // bits 51..63 hold five things as one number: cloud places (0 = default, 1..5 = slot + 1), Sets, Swing, Hold
  uint32_t w = 0;
  for (int i = 0; i < 3; ++i) w = w * 6 + (HomeGrid(i) + 1);
  w = ((w * 2 + sets_on) * 4 + swing_i) * 3 + hold_i;
  Pack(data, PackLocation{51, 13}, w);
  return data;
}

FLASHMEM void Pond::OnDataReceive(uint64_t data) {
  time_i = Clamp(Unpack(data, PackLocation{0, 4}), 0, 15);
  rain_i = Clamp(Unpack(data, PackLocation{4, 4}), 0, 9);
  wind_i = Clamp(Unpack(data, PackLocation{8, 4}), 0, 10);
  clouds_n = Clamp(Unpack(data, PackLocation{12, 2}), 0, 3);
  sky_mode = Clamp(Unpack(data, PackLocation{14, 2}), 0, SKY_CYCLE);
  mood = Clamp(Unpack(data, PackLocation{16, 3}), 0, 4);
  root = Clamp(Unpack(data, PackLocation{19, 4}), 0, 11);
  range_i = Clamp(Unpack(data, PackLocation{23, 2}), 0, 3);
  base_oct = Clamp(Unpack(data, PackLocation{25, 3}), 0, 4);
  deep_i = Clamp(Unpack(data, PackLocation{28, 2}), 0, 2);
  jump_i = Clamp(Unpack(data, PackLocation{30, 4}), 0, 10);
  out_src[0] = Clamp(Unpack(data, PackLocation{34, 3}), 0, O_LAST);
  out_src[1] = Clamp(Unpack(data, PackLocation{37, 3}), 0, O_LAST);
  cv_tgt[0] = Clamp(Unpack(data, PackLocation{40, 3}), 0, CV_LAST);
  cv_tgt[1] = Clamp(Unpack(data, PackLocation{43, 3}), 0, CV_LAST);
  sync_on = Unpack(data, PackLocation{46, 1}) ? 1 : 0;
  tight_i = Clamp(Unpack(data, PackLocation{47, 3}), 0, 4);
  qnt_on = Unpack(data, PackLocation{50, 1}) ? 1 : 0;
  pend_note = pend_plant = false;
  uint32_t w = Unpack(data, PackLocation{51, 13});
  hold_i = w % 3; w /= 3;
  swing_i = w % 4; w /= 4;
  sets_on = w % 2; w /= 2;
  static const int kHome[3] = {22, 70, 108}; // where the clouds start when a preset has no position
  for (int i = 2; i >= 0; --i) {
    const int v = int(w % 6); w /= 6;
    cloud_x[i] = int32_t(v ? 8 + (v - 1) * 28 : kHome[i]) * 65536;
  }
  swing_wait = 0; beat = 0; clk_step = fire_step = 0;
  last_n = -1; sway_i = 0; sway_clk = 0; sway_px = 0; latch_i = scene_i = phrase_i = phrase_ctr = 0; latched = false; hist_count = hist_head = loop_n = loop_pos = 0;
  row_i = 0; SyncCursor();                        // a loaded preset opens on the Page row (Feel, Amt and Rot are kept)
  applied_scale = -1; // re-send the scale to the quantizer
  time_m = time_i; rain_m = rain_i; jump_m = jump_i; wind_m = int8_t(wind_i) - 5;
}

// text for a parameter's current value (at most 4 characters)
FLASHMEM void Pond::ValueStr(int c, char *buf) const {
  const char *s = "";
  switch (c) {
  case C_TIME: s = kPondSpeedLbl[time_i]; break;
  case C_SKY: s = kPondSkyLbl[sky_mode]; break;
  case C_MOOD: s = kPondMoodLbl[mood]; break;
  case C_ROOT: s = kPondRootLbl[root]; break;
  case C_OUT1: s = kPondOutLbl[out_src[0]]; break;
  case C_OUT2: s = kPondOutLbl[out_src[1]]; break;
  case C_CV1: s = kPondCvLbl[cv_tgt[0]]; break;
  case C_CV2: s = kPondCvLbl[cv_tgt[1]]; break;
  case C_SYNC: s = sync_on ? "On" : "Off"; break;
  case C_QNT: s = qnt_on ? "On" : "Off"; break;
  case C_SETS: s = sets_on ? "On" : "Off"; break;
  case C_SWING: s = kPondSwingLbl[swing_i]; break;
  case C_HOLD: s = kPondHoldLbl[hold_i]; break;
  case C_LATCH: s = latched ? "LOCK" : kPondLatchLbl[latch_i]; break;
  case C_SCENE: if (!scene_i) s = "Off"; else { snprintf(buf, 5, "%d", scene_i); return; } break;
  case C_PHRASE: if (!phrase_i) s = "Off"; else { snprintf(buf, 5, "%d", kPondPhrase[phrase_i]); return; } break;
  case C_CPOS: snprintf(buf, 5, "%d", SlotOf(CloudCx(SelCloud(), false)) + 1); return;
  case C_PICK: snprintf(buf, 5, "%d", SelCloud() + 1); return;
  case C_TIGHT: s = kPondTightLbl[tight_i]; break;
  case C_PAGE: s = kPondGroupLbl[page_i]; break;
  case C_FEEL: s = kPondFeelLbl[feel_i]; break;
  case C_AMT:
    if (!feel_i) s = "--";
    else if (feel_i == F_BREAK) { snprintf(buf, 5, "%d", amt_i + 1); return; }
    else s = kPondDivLbl[amt_i & 3];
    break;
  case C_ROT: if (!feel_i) s = "--"; else { snprintf(buf, 5, "%d", rot_i); return; } break;
  case C_SWAY:
    if (!sway_i) s = "Off";
    else { snprintf(buf, 5, "%c%d", sway_i > 5 ? 'H' : 'S', sway_i > 5 ? sway_i - 5 : int(sway_i)); return; }
    break;
  case C_SWLEN: snprintf(buf, 5, "%d", kPondSwayLen[swlen_i]); return;
  default: break;
  }
  if (s[0]) {
    strncpy(buf, s, 4);
    buf[4] = 0;
    return;
  }
  int v = 0;
  switch (c) {
  case C_RAIN: v = rain_i; break;
  case C_WIND: v = int(wind_i) - 5; break;
  case C_CLOUDS: v = clouds_n; break;
  case C_RANGE: v = range_i + 1; break;
  case C_OCT: v = base_oct; break;
  case C_DEEP: v = deep_i; break;
  case C_JUMP: v = jump_i; break;
  }
  if (c == C_WIND && v > 0) snprintf(buf, 5, "+%d", v);
  else snprintf(buf, 5, "%d", v);
}

FLASHMEM void Pond::View() {
  full_ = false;
  DrawScene();
  DrawRows();
}

// two rows under the small pond: row 0 of every page is the Page row, so the first screen is Page + the first setting
FLASHMEM void Pond::DrawRows() const {
  const int n = PageRows(page_i);
  const int first = row_i & ~1;
  for (int k = 0; k < 2; ++k) {
    const int pos = first + k;
    if (pos > n) break;                                  // an odd number of rows: the last one stands alone
    const int c = pos ? PageRow(page_i, pos - 1) : int(C_PAGE);
    const int y = 41 + k * 11;
    char buf[8];
    ValueStr(c, buf);
    gfxPrint(1, y, kPondLabel[c]);
    gfxPrint(37, y, buf);
    if (cursor == c) gfxCursor(0, y + 8, 62, kPondLabel[c]);
  }
  // the page name sits in the header's free space (the edit-mode header would be drawn over it)
  if (!EditMode()) gfxPrint((hemisphere & 1) ? 2 : 34, 2, kPondGroupLbl[page_i]);
}

FLASHMEM void Pond::DrawFullScreen() {
  full_ = true;
  graphics.clearRect(0, 0, 128, 13); // our own readout replaces the title strip
  DrawScene();

  // readout of the selected parameter (left) and the key (right)
  char buf[8];
  ValueStr(cursor, buf);
  graphics.setPrintPos(1, 2);
  graphics.print(kPondLabel[cursor]);
  graphics.print(" ");
  graphics.print(buf);
  const int w = 6 * (strlen(kPondLabel[cursor]) + 1 + strlen(buf)) + 1;
  if (EditMode()) graphics.invertRect(0, 1, w, 10);
  else if (CursorBlink()) graphics.drawLine(0, 11, w, 11);
  graphics.setPrintPos(76, 2);                       // x 56..72 is where the full-screen frame draws its markers
  graphics.print(kPondGroupLbl[page_i]);
  graphics.setPrintPos(109, 2);
  graphics.print(IsDay() ? "MAJ" : "min");
  full_ = false;
}

FLASHMEM void Pond::Ellipse(int cx, int cy, int rx, int ry, bool gap) const {
  const int n = rx * 5 > 24 ? rx * 5 : 24;
  for (int i = 0; i < n; ++i) {
    if (gap && (i % 3) == 2) continue;
    const float a = 6.2831853f * i / n;
    P(cx + int(lroundf(rx * cosf(a))), cy + int(lroundf(ry * sinf(a))));
  }
}

FLASHMEM void Pond::DrawSky() const {
  const float PI_ = 3.14159265f;
  bool day;
  float u;
  if (sky_mode == SKY_SUN) { day = true; u = 0.45f; }
  else if (sky_mode == SKY_MOON) { day = false; u = 0.55f; }
  else {
    const float ph = sky_ph / 65536.0f;
    day = ph < 0.5f;
    u = fmodf(ph, 0.5f) * 2.0f;
  }
  const int cx = int(8 + 112 * u);
  const int cy = int(38 - 17 * sinf(PI_ * u));
  if (day) {
    for (int dy = -4; dy <= 4; ++dy)
      for (int dx = -4; dx <= 4; ++dx)
        if (dx * dx + dy * dy <= 14) P(cx + dx, cy + dy);
    for (int k = 0; k < 8; ++k) {
      const float a = k * PI_ / 4;
      P(cx + int(lroundf(6.2f * cosf(a))), cy + int(lroundf(6.2f * sinf(a))));
      P(cx + int(lroundf(7.4f * cosf(a))), cy + int(lroundf(7.4f * sinf(a))));
    }
  } else {
    for (int dy = -5; dy <= 5; ++dy)
      for (int dx = -5; dx <= 5; ++dx)
        if (dx * dx + dy * dy <= 20 && (dx - 2) * (dx - 2) + (dy + 1) * (dy + 1) > 17) P(cx + dx, cy + dy);
    const int t = int(time_acc >> 8);
    for (int s = 0; s < 10; ++s)
      if (((t / 9 + kPondStar[s][0]) % 5) != 0) P(kPondStar[s][0], kPondStar[s][1]);
  }
}

// a cloud: outline of three humps on a flat base, cleared inside so it hides the sun and moon
FLASHMEM void Pond::DrawCloud(int i) const {
  const int w = kPondCloudW[i], y = kPondCloudY[i];
  const int cx = CloudCx(i);
  const int x0 = cx - (w >> 1), x1 = cx + (w >> 1);
  const float hx[3] = {cx - w * 0.28f, float(cx), cx + w * 0.27f};
  const float hy[3] = {y - 1.0f, y - 3.0f, y - 1.0f};
  const float hr[3] = {w * 0.18f, w * 0.24f, w * 0.17f};
  int prev = -1;
  for (int x = x0; x <= x1; ++x) {
    float top = y - 2.0f;
    for (int h = 0; h < 3; ++h) {
      const float dx = x - hx[h];
      if (dx > -hr[h] && dx < hr[h]) {
        const float t = hy[h] - sqrtf(hr[h] * hr[h] - dx * dx);
        if (t < top) top = t;
      }
    }
    const int ti = int(lroundf(top));
    ClearCol(x, ti, y);
    P(x, ti);
    P(x, y);
    if (prev >= 0 && x > x0) L(x - 1, prev, x, ti);
    prev = ti;
  }
  L(x0, y - 2, x0, y); // ends
  L(x1, y - 2, x1, y);
  // while Pick / Pos is selected, a little arrow under the picked cloud shows which one it is
  if ((cursor == C_PICK || cursor == C_CPOS) && i == SelCloud()) {
    P(cx - 2, y + 3); P(cx - 1, y + 3); P(cx, y + 3); P(cx + 1, y + 3); P(cx + 2, y + 3);
    P(cx - 1, y + 4); P(cx, y + 4); P(cx + 1, y + 4);
    P(cx, y + 5);
  }
}

FLASHMEM void Pond::DrawPlant(int i) const {
  const int x = kPondPlantX[i], top = kPondPlantTop[i], kind = kPondPlantKind[i];
  const float ph = kPondPlantPh[i] / 10.0f;
  const int base = kWater + kPondFloor[x];
  const int h = base - top;
  const float t = (time_acc >> 8) / 40.0f;
  const float amp = 2.2f * (1.0f + shake[i] / 10.0f);
  int sx[64], sy[64];
  const int n = h < 63 ? h : 63;
  for (int k = 0; k <= n; ++k) {
    sx[k] = int(lroundf(x + sinf(t + ph + k * 0.09f) * amp * k / h));
    sy[k] = base - k;
    P(sx[k], sy[k]);
  }
  if (kind == 0) { // frond: paired leaves shrinking toward the tip
    int j = 0;
    for (int k = 6; k < n; k += 5, ++j) {
      int L_ = int(5 - 4.0f * k / h) + 1;
      if (L_ < 2) L_ = 2;
      const int sw = int(lroundf(sinf(t + ph + j) * 0.8f));
      L(sx[k], sy[k], sx[k] - L_ - sw, sy[k] - int(L_ * 0.7f));
      L(sx[k], sy[k], sx[k] + L_ + sw, sy[k] - int(L_ * 0.7f) - 1);
    }
    P(sx[n], sy[n] - 1);
    P(sx[n], sy[n] - 2);
  } else if (kind == 1) { // water lily: stem to a flat pad on the surface
    const int cx = sx[n];
    const int bob = shake[i] ? (shake[i] / 8) % 2 : 0;
    for (int d = 0; d < 360; d += 12) {
      if (d > 335 || d < 15) continue; // notch
      const float a = d * 0.0174533f;
      P(cx + int(lroundf(7 * cosf(a))), kWater - 1 + bob + int(lroundf(2 * sinf(a))));
    }
    P(cx, kWater - 2 + bob);
    P(cx + 1, kWater - 2 + bob);
    const int m = n / 2;
    L(sx[m], sy[m], sx[m] - 5, sy[m] - 3);
  } else { // low weed with wavy leaves
    for (int j = 0; j < 5; ++j) {
      const int bx = x - 6 + j * 3;
      for (int k = 0; k < 10; ++k)
        P(bx + int(lroundf(sinf(t + ph + j + k * 0.35f) * 1.5f * k / 10.0f)), base - k);
    }
  }
}

FLASHMEM void Pond::DrawFish() const {
  const int t = int(time_acc >> 8);
  const char *const *spr = ((t / 7) & 1) ? kPondFishB : kPondFishA;
  const int fx = int(fish_x >> 16);
  int fy = 55 + int(lroundf(1.8f * sinf(t / 35.0f)));
  if (fish_jump >= 0) fy = 55 - fish_h;
  for (int r = 0; r < 5; ++r)
    for (int c = 0; c < 13; ++c)
      if (spr[r][c] == '#') {
        const int cc = fish_dir > 0 ? 12 - c : c; // sprite has its nose on the left
        P(fx + cc - 6, fy + r - 2);
      }
}

FLASHMEM void Pond::DrawScene() const {
  DrawSky();
  const int t = int(time_acc >> 8);
  // water surface (dotted) and pond floor
  for (int x = 0; x < 128; ++x)
    if (((x + t / 8) % 4) == 0) P(x, kWater + (((x / 3 + t / 10) % 5) == 0 ? 1 : 0));
  for (int x = 0; x < 128; x += 2) P(x, kWater + kPondFloor[x]);
  for (int i = 0; i < 5; ++i) DrawPlant(i);
  for (int i = 0; i < 3; ++i) if (i < clouds_n) DrawCloud(i);
  DrawFish();
  if (latched) { for (int y = 16; y < 20; ++y) for (int x = 119; x < 125; ++x) P(x, y); P(120, 15); P(123, 15); } // a small padlock
  for (int i = 0; i < kMaxDrops; ++i) {
    if (!drops[i].on) continue;
    const int y = int(drops[i].y >> 16);
    for (int k = 0; k < 4; ++k) P(drops[i].x, y - k);
  }
  for (int i = 0; i < kMaxRipples; ++i) {
    if (!ripples[i].on) continue;
    const int r = int(ripples[i].r >> 16);
    Ellipse(ripples[i].x, kWater + 2, r, (r * 64) >> 8, r > 8);
  }
}
