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

// Beats: four ready-made kick + snare beats for live techno, played with EuclidX maths, plus a fifth
// slot (Hand) that you draw yourself, step by step.
//
// Each jack plays one of four voices you choose: Kick, Snare, Clsd (closed hat) or Open (open hat). The defaults are
// A = Kick and B = Snare, as before. Run two Beats, one on kick + snare and one on closed + open hat, for a kit.
// Every beat has all four voices. Each jack can also be shifted left or right along the bar (Sh A, Sh B).
//
// Every beat's kick and snare is a pair of Euclidean patterns (Length, Fill, Rotate, Padding: the same four numbers
// EuclidX uses, run through the same EuclideanPattern() function), one for the kick and one for the snare:
//
//   1 Flor  four to the floor  kick 16/4/0        snare 16/2/4
//   2 Funk  Funky Drummer      kick 14/4/0 pad 2  snare 16/2/4
//   3 Brk   spaced break       kick 16/3/0        snare 16/2/4
//   4 Fill  kick floor + roll  kick 16/4/0        snare 16/7/0
//   5 Hand  drawn by you       starts as an Amen-style break; edit it with the Step, Hit and Load rows
//
// trigger input 1: clock (one step per pulse, 16 steps make a bar)
// trigger input 2: Next beat, Fill, or Reset (row Trig)
// CV 1 / CV 2 (rows CV A, CV B): assignable (Beat = 0..5V moves up the beats from the one you picked, 1V each; Drop = gate, Fill = gate)
// Out 1 / Out 2 are jacks A and B: the voice you picked for each (rows Out A, Out B), moved along the bar by Sh A / Sh B
//
// Two pages (the Page row is first on each and is not saved):
//   Play:  Drop (Off, A, B, A+B: that jack goes quiet), Beat, Fill (Off or On: a held fill)
//   Setup: Out A, Out B, Sh A, Sh B, CV A, CV B, Trig, Chg, then Step, Hit, Load for the Hand beat
// Hit (while drawing Hand): Off, A (the kick line), B (the snare line) or A+B for the chosen step.
//
// Nothing changes in the middle of a bar: a new beat, a Drop or a Fill waits for the next switch point,
// which is every 8, 16 or 32 steps (setting Chg). The pattern itself always stays on the 16 step bar grid.
//
// Only Controller, Step, Apply, Rebuild and the small mask helpers run every tick or step, so only they live in fast memory.
// Drawing, menus and saving are FLASHMEM, like the other custom applets.

struct BeatPart { uint8_t len, fill, rot, pad; };
struct BeatDef { BeatPart kick, snare; };

// The four beats. len + pad must be 16 so every pattern fits one bar exactly.
static const BeatDef kBeatDef[4] PROGMEM = {
  { {16, 4, 0, 0}, {16, 2, 4, 0} },   // Flor: four to the floor
  { {14, 4, 0, 2}, {16, 2, 4, 0} },   // Funk: Funky Drummer style kick
  { {16, 3, 0, 0}, {16, 2, 4, 0} },   // Brk:  spaced break
  { {16, 4, 0, 0}, {16, 7, 0, 0} },   // Fill: kick keeps the floor, busy snare roll
};
static const char *const kBeatName[5] PROGMEM = { "Flor", "Funk", "Brk", "Fill", "Hand" };
static const char *const kBeatLabel[15] PROGMEM = { "Beat", "Chg", "Drop", "Trig", "CV A", "CV B", "Out A", "Out B", "Sh A", "Sh B", "Step", "Hit", "Load", "Page", "Fill" };
static const char *const kBeatPageLbl[2] PROGMEM = { "Play", "Setup" };
static const char *const kBeatOnLbl[2] PROGMEM = { "Off", "On" };
static const char *const kBeatDropLbl[4] PROGMEM = { "Off", "A", "B", "A+B" };   // which jack goes quiet
static const char *const kBeatVoiceLbl[4] PROGMEM = { "Kick", "Snr", "Clsd", "Open" };
static const char kBeatVoiceLetter[4] PROGMEM = { 'K', 'S', 'C', 'O' };
// Hats for each beat (bit n = step n + 1), from memory, so edit to taste. Open hats sit where the closed hat is left out.
//   Flor: techno, open hat on every offbeat 8th, closed hat on the other 16ths     Funk: 16ths, one open hat late in the bar
//   Brk:  8ths with a ghost 16th, open hat on the "and" of 4                        Fill: plain 8ths (the snare is busy)
// The Hand slot uses the Flor hats (only its kick and snare are drawn by you).
static const uint16_t kBeatClosed[4] PROGMEM = { 0xBBBB, 0xFBFF, 0x1D55, 0x5555 };
static const uint16_t kBeatOpen[4] PROGMEM = { 0x4444, 0x0400, 0x4000, 0x0000 };
static const char *const kBeatT2Lbl[3] PROGMEM = { "Next", "Fill", "Rst" };
static const char *const kBeatCvLbl[4] PROGMEM = { "Off", "Beat", "Drop", "Fill" };
static const char *const kBeatHitLbl[4] PROGMEM = { "Off", "A", "B", "A+B" };   // A = the drawn kick line, B = the drawn snare line
// Load copies a starting point into the Hand slot (-- = leave it alone). Blnk is a single kick on step 1.
static const char *const kBeatLoadLbl[7] PROGMEM = { "--", "Amen", "Flor", "Funk", "Brk", "Fill", "Blnk" };
// Amen-style start for Hand (from memory, so edit to taste): kick on steps 1, 3, 11; snare on 5, 8, 13, 16
static const uint16_t kHandKick = (1u << 0) | (1u << 2) | (1u << 10);
static const uint16_t kHandSnare = (1u << 4) | (1u << 7) | (1u << 12) | (1u << 15);

class Beats : public HemisphereApplet {
public:
  enum BeatsCursor { C_BEAT, C_CHG, C_DROP, C_T2, C_CV1, C_CV2, C_OUT1, C_OUT2, C_SH1, C_SH2, C_STEP, C_HIT, C_LOAD, C_PAGE, C_FILL, MAX_CURSOR = C_FILL };
  // Two pages. The Page row is first on each; turn it to change page. It is not saved (always starts on Play).
  enum BeatsPage { PG_PLAY, PG_SETUP, PG_LAST = PG_SETUP };
  static constexpr uint8_t kPageLen[2] = { 4, 12 };
  static constexpr uint8_t kPageRow[2][12] = {
    { C_PAGE, C_DROP, C_BEAT, C_FILL },                                                                                   // Play
    { C_PAGE, C_OUT1, C_OUT2, C_SH1, C_SH2, C_CV1, C_CV2, C_T2, C_CHG, C_STEP, C_HIT, C_LOAD },                            // Setup
  };
  enum BeatsVoice { V_KICK, V_SNARE, V_CLOSED, V_OPEN, V_LAST = V_OPEN };
  enum { SLOT_FILL = 3, SLOT_HAND = 4, SLOT_LAST = SLOT_HAND };
  enum BeatsT2 { T2_NEXT, T2_FILL, T2_RESET, T2_LAST = T2_RESET };
  enum BeatsCv { CV_OFF, CV_BEAT, CV_DROP, CV_FILL, CV_LAST = CV_FILL };

  static constexpr int kBar = 16;                   // steps in one pattern
  static constexpr int kWrap = 32;                  // the step counter wraps here (8, 16 and 32 all divide it)
  static constexpr int kGateHigh = 2 * ONE_OCTAVE;  // CV gate goes high above 2V
  static constexpr int kGateLow = (3 * ONE_OCTAVE) / 2;  // and low again below 1.5V
  static constexpr int kBeatSpan = 5 * ONE_OCTAVE;  // Beat CV: 0 to 5V split into five zones

  const char *applet_name() { return "Beats"; }
  const uint8_t *applet_icon() { return PhzIcons::drumMap; }

  void Start();
  void View();
  void DrawFullScreen() override;
  void OnEncoderMove(int direction);
  uint64_t OnDataRequest();
  void OnDataReceive(uint64_t data);

  void Controller() {
    ReadCv();
    if (Clock(1)) OnTrigger2();
    if (Clock(0)) Step();
  }

protected:
  void SetHelp();

private:
  // ---- saved settings (see OnDataRequest) ----
  int cursor = 0;
  uint8_t page_i = PG_PLAY;                // the page you are on (not saved)
  uint8_t fill_i = 0;                      // the Fill row: a held fill from the next switch point (not saved)
  uint8_t beat_i = 0;                      // the beat you picked (0..3)
  uint8_t chg_i = 1;                       // switch point every 8, 16 or 32 steps
  uint8_t drop_i = 0;                      // 0 Off, 1 A, 2 B, 3 A+B (also the jack mask: bit 0 = A, bit 1 = B)
  uint8_t t2_i = T2_NEXT;
  uint8_t cv_tgt[2] = { CV_BEAT, CV_DROP };
  uint8_t out_v[2] = { V_KICK, V_SNARE };    // the voice each jack plays
  int8_t shift[2] = { 0, 0 };                // each jack's pattern moved along the bar: -8 (earlier) .. +7 (later)
  uint16_t hand[2] = { kHandKick, kHandSnare };  // the drawn beat: kick, snare (bit n = step n + 1)

  // ---- editing the drawn beat (not saved) ----
  uint8_t step_i = 0;                      // step being edited, 0..15
  uint8_t load_i = 0;                      // last Load choice, shown on screen

  // ---- what is playing ----
  uint8_t pos = 0;                         // the next step to play, 0..31
  uint8_t play_s = 255;                    // the step just played (0..15), 255 = none yet
  uint8_t cur_beat = 0;                    // beat in use since the last switch point
  uint8_t cur_drop = 0;                    // Drop in use since the last switch point
  bool cur_fill = false;                   // the fill beat is playing because of a Fill request
  uint16_t mask[4] = {0, 0, 0, 0};         // 16 step patterns, one per voice: kick, snare, closed hat, open hat

  // ---- requests waiting for the next switch point ----
  bool fill_once = false;                  // a trigger input 2 pulse asked for one fill
  bool reset_req = false;                  // restart the bar on the next clock
  bool gate_hi[2] = {false, false};
  bool cv_drop = false, cv_fill = false;
  uint8_t cv_beat = 0;                     // Beat CV: 0..4 steps added to the beat you picked

  bool full_ = false;

  static int BClamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
  int ChgLen() const { return 8 << chg_i; }

  // ---- inputs ----
  void ReadCv() {
    cv_beat = 0;
    cv_drop = cv_fill = false;
    ForEachChannel(ch) {
      const int t = cv_tgt[ch];
      if (t == CV_OFF) continue;
      const int v = In(ch);
      if (t == CV_BEAT) {
        // 0..5V in five zones of 1V, added to the beat you picked (so an unpatched jack changes nothing)
        const int z = v <= 0 ? 0 : BClamp((v * 5) / kBeatSpan, 0, SLOT_LAST);
        if (z > cv_beat) cv_beat = z;
        continue;
      }
      if (v > kGateHigh) gate_hi[ch] = true;
      else if (v < kGateLow) gate_hi[ch] = false;
      if (gate_hi[ch]) { if (t == CV_DROP) cv_drop = true; else cv_fill = true; }
    }
  }

  void OnTrigger2() {
    switch (t2_i) {
    case T2_NEXT: beat_i = beat_i == 0 ? 1 : (beat_i == 1 ? 2 : (beat_i == 2 ? SLOT_HAND : 0)); break;  // Flor, Funk, Brk, Hand, Flor ... (Fill is for Fill)
    case T2_FILL: fill_once = true; break;
    case T2_RESET: reset_req = true; break;
    }
  }

  // ---- what the next switch point will do ----
  int WantBeat() const { return BClamp(beat_i + cv_beat, 0, SLOT_LAST); }
  bool WantFill() const { return fill_once || cv_fill || fill_i; }
  int PendingBeat() const { return WantFill() ? int(SLOT_FILL) : WantBeat(); }
  int PendingDrop() const { return cv_drop ? (drop_i ? drop_i : 3) : drop_i; }   // a Drop gate with the row Off silences both

  // ---- the clock ----
  void Step() {
    if (reset_req) { pos = 0; reset_req = false; }
    if ((pos % ChgLen()) == 0) Apply();
    const int s = pos % kBar;
    ForEachChannel(ch) {
      if (Dropped(ch)) continue;                                  // dropped: stay quiet
      if ((JackMask(ch) >> s) & 1u) ClockOut(ch);
    }
    play_s = s;
    pos = (pos + 1) % kWrap;
  }

  // a switch point: take up the waiting beat, Fill and Drop
  void Apply() {
    cur_fill = WantFill();
    fill_once = false;
    cur_beat = cur_fill ? int(SLOT_FILL) : WantBeat();
    cur_drop = PendingDrop();
    Rebuild();
  }

  void Rebuild() {
    const int hats = cur_beat == SLOT_HAND ? 0 : cur_beat;      // Hand plays the Flor hats
    mask[V_CLOSED] = kBeatClosed[hats];
    mask[V_OPEN] = kBeatOpen[hats];
    if (cur_beat == SLOT_HAND) { mask[V_KICK] = hand[0]; mask[V_SNARE] = hand[1]; return; }
    for (int v = 0; v < 2; ++v) {
      const BeatPart &p = v ? kBeatDef[cur_beat].snare : kBeatDef[cur_beat].kick;
      mask[v] = EuclideanPattern(p.len, p.fill, p.rot, p.pad) & 0xFFFFu;
    }
  }

  // what jack ch plays: its voice's pattern moved along the bar (later when shift is positive, wrapping round)
  uint16_t JackMask(int ch) const {
    const unsigned n = unsigned(shift[ch]) & 15u;
    const uint32_t m = mask[out_v[ch]];
    return uint16_t(((m << n) | (m >> (16u - n))) & 0xFFFFu);
  }
  // Drop A silences jack A, B silences jack B, A+B both, whatever voice each jack plays
  bool Dropped(int ch) const { return (cur_drop >> ch) & 1; }

  // ---- drawing (all FLASHMEM, see below) ----
  void Box(int x, int y, int w, int h) const { graphics.drawRect(x + (full_ ? 0 : gfx_offset), y, w, h); }
  void Hollow(int x, int y, int w, int h) const {
    Box(x, y, w, h);
    graphics.clearRect(x + 1 + (full_ ? 0 : gfx_offset), y + 1, w - 2, h - 2);
  }
  bool Editing() const { return cursor == C_STEP || cursor == C_HIT; }
  // which page a row is on (the Page row is on the page you are on) and where it sits in that page's list
  int RowPage(int c) const {
    if (c == C_PAGE) return page_i;
    for (int p = 0; p < 2; ++p) for (int i = 1; i < kPageLen[p]; ++i) if (kPageRow[p][i] == c) return p;
    return page_i;
  }
  int RowIndex(int p, int c) const { for (int i = 0; i < kPageLen[p]; ++i) if (kPageRow[p][i] == c) return i; return 0; }
  int HitAt(int s) const { return ((hand[0] >> s) & 1) | (((hand[1] >> s) & 1) << 1); }
  void LoadHand(int k);
  void DrawGrid(int x0, int y0, int stride, int cw, int ch_h, int gap) const;
  void DrawRows() const;
  void ValueStr(int c, char *buf) const;
};
constexpr uint8_t Beats::kPageLen[2];
constexpr uint8_t Beats::kPageRow[2][12];

// ---------------------------------------------------------------------------------------

FLASHMEM void Beats::Start() {
  pos = 0;
  play_s = 255;
  cur_fill = false;
  fill_once = reset_req = false;
  fill_i = 0; page_i = PG_PLAY;
  Apply();   // show (and be ready to play) the chosen beat from the first clock
}

FLASHMEM void Beats::SetHelp() {
  //                    "-------" <-- Label size guide
  help[HELP_DIGITAL1] = "Clock";
  help[HELP_DIGITAL2] = t2_i == T2_NEXT ? "Next" : (t2_i == T2_FILL ? "Fill" : "Reset");
  help[HELP_CV1]      = kBeatCvLbl[cv_tgt[0]];
  help[HELP_CV2]      = kBeatCvLbl[cv_tgt[1]];
  help[HELP_OUT1]     = kBeatVoiceLbl[out_v[0]];
  help[HELP_OUT2]     = kBeatVoiceLbl[out_v[1]];
  help[HELP_EXTRA1]   = "Enc: Select/Edit";
  help[HELP_EXTRA2]   = "     Parameters";
}

FLASHMEM void Beats::OnEncoderMove(int direction) {
  if (!EditMode()) {
    page_i = RowPage(cursor);
    const int n = kPageLen[page_i];
    int i = RowIndex(page_i, cursor) + direction;
    i = ((i % n) + n) % n;
    cursor = kPageRow[page_i][i];
    return;
  }
  switch (cursor) {
  case C_PAGE: page_i = BClamp(page_i + direction, 0, PG_LAST); break;
  case C_FILL: fill_i = BClamp(fill_i + direction, 0, 1); break;
  case C_BEAT: beat_i = BClamp(beat_i + direction, 0, SLOT_LAST); break;
  case C_CHG: chg_i = BClamp(chg_i + direction, 0, 2); break;
  case C_DROP: drop_i = BClamp(drop_i + direction, 0, 3); break;
  case C_T2: t2_i = BClamp(t2_i + direction, 0, T2_LAST); break;
  case C_CV1: cv_tgt[0] = BClamp(cv_tgt[0] + direction, 0, CV_LAST); break;
  case C_CV2: cv_tgt[1] = BClamp(cv_tgt[1] + direction, 0, CV_LAST); break;
  case C_OUT1: out_v[0] = BClamp(out_v[0] + direction, 0, V_LAST); break;
  case C_OUT2: out_v[1] = BClamp(out_v[1] + direction, 0, V_LAST); break;
  case C_SH1: shift[0] = BClamp(shift[0] + direction, -8, 7); break;
  case C_SH2: shift[1] = BClamp(shift[1] + direction, -8, 7); break;
  case C_STEP: step_i = BClamp(step_i + direction, 0, kBar - 1); break;
  case C_HIT: {
    // Off, Kick, Snr, Both for the chosen step. You hear the change at once if Hand is playing.
    const int v = BClamp(HitAt(step_i) + direction, 0, 3);
    hand[0] = (hand[0] & ~(1u << step_i)) | ((v & 1u) << step_i);
    hand[1] = (hand[1] & ~(1u << step_i)) | (((v >> 1) & 1u) << step_i);
    load_i = 0;
    if (cur_beat == SLOT_HAND) Rebuild();
    break;
  }
  case C_LOAD:
    load_i = BClamp(load_i + direction, 0, 6);
    if (load_i) {
      LoadHand(load_i - 1);
      if (cur_beat == SLOT_HAND) Rebuild();
    }
    break;
  }
}

// copy a starting point into the Hand slot: 0 Amen, 1..4 the four beats, 5 a single kick on step 1
FLASHMEM void Beats::LoadHand(int k) {
  if (k == 0) { hand[0] = kHandKick; hand[1] = kHandSnare; }
  else if (k <= 4) {
    ForEachChannel(ch) {
      const BeatPart &p = ch ? kBeatDef[k - 1].snare : kBeatDef[k - 1].kick;
      hand[ch] = EuclideanPattern(p.len, p.fill, p.rot, p.pad) & 0xFFFFu;
    }
  } else { hand[0] = 1; hand[1] = 0; }
}

// Bits 0..11 are the six settings. Bit 12 is the top bit of Beat (so Beats saved before Hand existed still load).
// Bits 13..28 are the Hand kick, 29..44 the Hand snare, and bit 45 says Hand was saved (otherwise it starts as Amen).
// Bits 46..57 (new): Out1 (2 bits), Out2 (2 bits, stored as voice XOR 1), Sh1 and Sh2 (4 bits each, two's complement).
// Every one of them is 0 in a preset saved before they existed, and 0 means Kick, Snare, no shift: the old behaviour.
FLASHMEM uint64_t Beats::OnDataRequest() {
  uint64_t data = 0;
  Pack(data, PackLocation{0, 2}, beat_i & 3);
  Pack(data, PackLocation{2, 2}, chg_i);
  Pack(data, PackLocation{4, 2}, drop_i == 2 ? 3 : (drop_i == 3 ? 2 : drop_i));   // presets from before: 1 (Kick) loads as A, 2 (All) as A+B
  Pack(data, PackLocation{6, 2}, t2_i);
  Pack(data, PackLocation{8, 2}, cv_tgt[0]);
  Pack(data, PackLocation{10, 2}, cv_tgt[1]);
  Pack(data, PackLocation{12, 1}, beat_i >> 2);
  Pack(data, PackLocation{13, 16}, hand[0]);
  Pack(data, PackLocation{29, 16}, hand[1]);
  Pack(data, PackLocation{45, 1}, 1);
  Pack(data, PackLocation{46, 2}, out_v[0]);
  Pack(data, PackLocation{48, 2}, out_v[1] ^ 1);
  Pack(data, PackLocation{50, 4}, unsigned(shift[0]) & 15u);
  Pack(data, PackLocation{54, 4}, unsigned(shift[1]) & 15u);
  return data;
}

FLASHMEM void Beats::OnDataReceive(uint64_t data) {
  beat_i = BClamp(Unpack(data, PackLocation{0, 2}) | (Unpack(data, PackLocation{12, 1}) << 2), 0, SLOT_LAST);
  chg_i = BClamp(Unpack(data, PackLocation{2, 2}), 0, 2);
  { const uint8_t dv = Unpack(data, PackLocation{4, 2}); drop_i = dv == 2 ? 3 : (dv == 3 ? 2 : dv); }
  t2_i = BClamp(Unpack(data, PackLocation{6, 2}), 0, T2_LAST);
  cv_tgt[0] = BClamp(Unpack(data, PackLocation{8, 2}), 0, CV_LAST);
  cv_tgt[1] = BClamp(Unpack(data, PackLocation{10, 2}), 0, CV_LAST);
  out_v[0] = BClamp(Unpack(data, PackLocation{46, 2}), 0, V_LAST);
  out_v[1] = BClamp(Unpack(data, PackLocation{48, 2}) ^ 1, 0, V_LAST);
  for (int ch = 0; ch < 2; ++ch) {
    const int raw = int(Unpack(data, PackLocation{50 + 4 * ch, 4}));
    shift[ch] = raw >= 8 ? raw - 16 : raw;
  }
  if (Unpack(data, PackLocation{45, 1})) {
    hand[0] = Unpack(data, PackLocation{13, 16}) & 0xFFFFu;
    hand[1] = Unpack(data, PackLocation{29, 16}) & 0xFFFFu;
  } else {
    hand[0] = kHandKick;
    hand[1] = kHandSnare;
  }
  load_i = 0;
  fill_once = false;
  fill_i = 0;   // Fill is not saved
  Apply();   // a preset takes hold at once, not at the next switch point
}

// ---- screens ----

FLASHMEM void Beats::ValueStr(int c, char *buf) const {
  const char *s = "";
  switch (c) {
  case C_BEAT: s = kBeatName[WantBeat()]; break;
  case C_PAGE: s = kBeatPageLbl[page_i]; break;
  case C_FILL: s = kBeatOnLbl[fill_i]; break;
  case C_CHG: snprintf(buf, 5, "%d", ChgLen()); return;
  case C_DROP: s = kBeatDropLbl[drop_i]; break;
  case C_T2: s = kBeatT2Lbl[t2_i]; break;
  case C_CV1: s = kBeatCvLbl[cv_tgt[0]]; break;
  case C_CV2: s = kBeatCvLbl[cv_tgt[1]]; break;
  case C_OUT1: s = kBeatVoiceLbl[out_v[0]]; break;
  case C_OUT2: s = kBeatVoiceLbl[out_v[1]]; break;
  case C_SH1: case C_SH2: {
    const int v = shift[c == C_SH2];
    snprintf(buf, 5, v > 0 ? "+%d" : "%d", v);
    return;
  }
  case C_STEP: snprintf(buf, 5, "%d", step_i + 1); return;
  case C_HIT: s = kBeatHitLbl[HitAt(step_i)]; break;
  case C_LOAD: s = kBeatLoadLbl[load_i]; break;
  }
  strncpy(buf, s, 4);
  buf[4] = 0;
}

// the two 16 step rows (kick on top, snare under it) and the playhead under them.
// While you edit the Hand beat (Step and Hit rows) the grid shows Hand, with a marker over the chosen step.
FLASHMEM void Beats::DrawGrid(int x0, int y0, int stride, int cw, int ch_h, int gap) const {
  const bool ed = Editing();
  const int ox = full_ ? 0 : gfx_offset;
  ForEachChannel(ch) {
    const int y = y0 + ch * (ch_h + gap);
    // while editing Hand the rows are its kick and snare; otherwise they are what each jack plays now
    const uint16_t row = ed ? hand[ch] : JackMask(ch);
    const bool muted = !ed && Dropped(ch);
    for (int s = 0; s < kBar; ++s) {
      const int x = x0 + s * stride;
      if ((row >> s) & 1u) {
        if (muted) Hollow(x, y, cw, ch_h);
        else Box(x, y, cw, ch_h);
      } else {
        // a single dot marks an empty step
        graphics.setPixel(x + cw / 2 + ox, y + ch_h / 2);
      }
    }
  }
  if (ed) {
    // the step being edited
    Box(x0 + step_i * stride, y0 - 4, cw, 2);
  } else {
    // switch points: a small tick above the kick row
    const int len = ChgLen();
    for (int s = 0; s < kBar; s += (len < kBar ? len : kBar))
      graphics.drawLine(x0 + s * stride + ox, y0 - 3, x0 + s * stride + ox, y0 - 2);
  }
  // playhead (only when what you see is what is playing)
  if (play_s < kBar && (!ed || cur_beat == SLOT_HAND)) Box(x0 + play_s * stride, y0 + 2 * ch_h + gap + 2, cw, 2);
}

FLASHMEM void Beats::View() {
  full_ = false;
  DrawGrid(0, 16, 4, 3, 5, 2);
  if (Editing()) {
    gfxPrint(1, 33, "Hand");
    char b2[8];
    snprintf(b2, 5, "#%d", step_i + 1);
    gfxPrint(32, 33, b2);
  } else {
    // status line: the beat now, and an arrow to the one waiting for the next switch point
    const int pb = PendingBeat();
    gfxPrint(1, 33, kBeatName[cur_beat]);
    if (pb != cur_beat) {
      gfxPrint(26, 33, ">");
      gfxPrint(32, 33, kBeatName[pb]);
    } else if (cur_drop) {   // (no room for the tag while a change is waiting; the hollow hits still show a Drop)
      gfxPrint(46, 33, "Drp");
      gfxInvert(45, 32, 19, 9);
    }
  }
  DrawRows();
}

// two parameter rows under the grid. The Page row stands alone; the rows after it go two to a screen.
FLASHMEM void Beats::DrawRows() const {
  const int pg = RowPage(cursor);
  const int n = kPageLen[pg];
  const int idx = RowIndex(pg, cursor);
  const int first = idx == 0 ? 0 : 1 + ((idx - 1) & ~1);
  for (int k = 0; k < 2; ++k) {
    const int i = first + k;
    if (i >= n || (first == 0 && k == 1)) break;
    const int c = kPageRow[pg][i];
    const int y = 41 + k * 11;
    char buf[8];
    ValueStr(c, buf);
    gfxPrint(1, y, kBeatLabel[c]);
    gfxPrint(37, y, buf);
    if (cursor == c) gfxCursor(0, y + 8, 62, kBeatLabel[c]);
  }
}

FLASHMEM void Beats::DrawFullScreen() {
  full_ = true;
  graphics.clearRect(0, 0, 128, 13); // our own readout replaces the title strip

  // readout of the selected parameter (left)
  char buf[8];
  ValueStr(cursor, buf);
  graphics.setPrintPos(1, 2);
  graphics.print(kBeatLabel[cursor]);
  graphics.print(" ");
  graphics.print(buf);
  const int w = 6 * (strlen(kBeatLabel[cursor]) + 1 + strlen(buf)) + 1;
  if (EditMode()) graphics.invertRect(0, 1, w, 10);
  else if (CursorBlink()) graphics.drawLine(0, 11, w, 11);
  // state flags (right)
  if (Editing()) {
    graphics.setPrintPos(82, 2);
    graphics.print("HAND");
  } else {
    if (cur_drop) {
      graphics.setPrintPos(76, 2);   // x 56..72 on the top row belongs to the frame's own icon
      graphics.print("DROP");
    }
    if (cur_fill) {
      graphics.setPrintPos(104, 2);
      graphics.print("FILL");
    }
  }

  // the two rows: one per jack (its voice letter, or A and B while drawing Hand), then the playhead
  ForEachChannel(ch) {
    const char lt[2] = { Editing() ? "AB"[ch] : kBeatVoiceLetter[out_v[ch]], 0 };
    graphics.setPrintPos(0, 20 + ch * 15);
    graphics.print(lt);
  }
  DrawGrid(9, 19, 7, 6, 10, 5);

  // the five beats: the one playing is inverted, the one waiting has an underline
  const int pb = PendingBeat();
  for (int b = 0; b <= SLOT_LAST; ++b) {
    const int x = 2 + b * 25;
    graphics.setPrintPos(x, 53);
    graphics.print(kBeatName[b]);
    if (b == cur_beat) graphics.invertRect(x - 1, 51, 26, 10);
    if (b == pb && pb != cur_beat) graphics.drawLine(x - 1, 62, x + 24, 62);
  }
  full_ = false;
}
