// Beats: four ready-made kick + snare beats for live techno, played with EuclidX maths, plus a fifth
// slot (Hand) that you draw yourself, step by step.
//
// Each jack plays one of four voices you choose: Kick, Snare, Clsd (closed hat) or Open (open hat). The defaults are
// Out 1 = Kick and Out 2 = Snare, as before. Run two Beats, one on kick + snare and one on closed + open hat, for a kit.
// Every beat has all four voices. Each jack can also be shifted left or right along the bar (Sh1, Sh2).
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
// trigger input 2: Next beat, Fill, or Reset (setting Trg2)
// CV 1 / CV 2: assignable (Beat = 0..5V moves up the beats from the one you picked, 1V each; Drop = gate, Fill = gate)
// Drop row: Off, A, B or A+B silences that jack (whatever voice it plays). A Drop gate with the row Off silences both.
// Out 1 / Out 2: the voice you picked for each jack (Out1, Out2 rows), moved along the bar by Sh1 / Sh2
//
// Nothing changes in the middle of a bar: a new beat, a Drop or a Fill waits for the next switch point,
// which is every 8, 16 or 32 steps (setting Chg). The pattern itself always stays on the 16 step bar grid.
//
// Rows are on four pages; the Page row (Play, Song, Jack, Hand) is first on each and is not saved:
//   Play: Drop, Beat, Fill, Perf      Song: Phr, PFil, PDrp, PNxt, Chg
//   Jack: Out1, Out2, Sh1, Sh2, CV1, CV2, Trg2      Hand: Step, Hit, Load (the drawn beat)
// The Fill row holds a fill on (like a Fill gate) from the next switch point; it is not saved either.
// Perf is the live move: Play, Fill, Kick (kick out) or Brk (everything out). It takes hold on the next bar line and stays until
// you turn it back to Play, so it works without patching anything. It is not saved with presets (a preset always loads at Play).
//
// Song layer (rows Phr, PFil, PDrp, PNxt; all Off by default, so a Beats that doesn't use it plays exactly as before):
// Beats counts bars from the first clock after a Reset. Phr groups them into phrases of 4, 8 or 16 bars, and four phrase
// boxes show where you are. The song rows then play the moves you would otherwise make by hand, on the bar lines:
//   PFil  On = the last bar of every phrase is a Fill bar        PDrp  1, 2 or 4 = the kick is out for the last bars
//   PNxt  On = every new phrase moves to the next beat (Flor, Funk, Brk, Hand, Flor ...)
// With the cursor on one of those rows the screen shows a BeatCount-style counter (bar : beat : quarter), the beat marks
// and the phrase boxes. The counter, digits and boxes are adapted from the BeatCount applet.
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
// Rows, in the order you meet them: the ones you play live first, the set-and-forget ones after them.
static const char *const kBeatLabel[20] PROGMEM = { "Perf", "Beat", "Drop", "Phr", "PFil", "PDrp", "PNxt", "Chg", "Trg2", "CV1", "CV2",
                                                    "Out1", "Out2", "Sh1", "Sh2", "Step", "Hit", "Load", "Page", "Fill" };
static const char *const kBeatPageLbl[4] PROGMEM = { "Play", "Song", "Jack", "Hand" };
static const char *const kBeatPerfLbl[4] PROGMEM = { "Play", "Fill", "Kick", "Brk" };   // Kick: kick out. Brk: everything out
static const char *const kBeatPhrLbl[4] PROGMEM = { "Off", "4", "8", "16" };     // bars per phrase
static const char *const kBeatOnLbl[2] PROGMEM = { "Off", "On" };
static const char *const kBeatPDropLbl[4] PROGMEM = { "Off", "1", "2", "4" };    // bars of kick out at the end of a phrase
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
static const char *const kBeatHitLbl[4] PROGMEM = { "Off", "Kick", "Snr", "Both" };
// Load copies a starting point into the Hand slot (-- = leave it alone). Blnk is a single kick on step 1.
static const char *const kBeatLoadLbl[7] PROGMEM = { "--", "Amen", "Flor", "Funk", "Brk", "Fill", "Blnk" };
// Amen-style start for Hand (from memory, so edit to taste): kick on steps 1, 3, 11; snare on 5, 8, 13, 16
static const uint16_t kHandKick = (1u << 0) | (1u << 2) | (1u << 10);
static const uint16_t kHandSnare = (1u << 4) | (1u << 7) | (1u << 12) | (1u << 15);

// Drawing helpers for the song page, adapted from BeatCount.h (Phazerville firmware).
// BeatCount: Copyright (c) 2026, padbangers. MIT licence:
//   Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
//   documentation files (the "Software"), to deal in the Software without restriction, including without limitation
//   the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and
//   to permit persons to whom the Software is furnished to do so, subject to the following conditions: The above
//   copyright notice and this permission notice shall be included in all copies or substantial portions of the
//   Software. THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT
//   LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT
//   SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
//   OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
//   DEALINGS IN THE SOFTWARE.
// G needs Rect(x, y, w, h). Forced inline so they end up in the (flash) caller, as in BeatCount.
namespace beatsong {
#define BEATSONG_UI inline __attribute__((always_inline))

template <typename G>
BEATSONG_UI void FillCircle(G &g, int cx, int cy, int r) {
  for (int dy = -r; dy <= r; ++dy) {
    int dx = 0;
    while ((dx + 1) * (dx + 1) + dy * dy <= r * r + r) ++dx;
    g.Rect(cx - dx, cy + dy, 2 * dx + 1, 1);
  }
}

template <typename G>
BEATSONG_UI void RingCircle(G &g, int cx, int cy, int r) {
  for (int dy = -r; dy <= r; ++dy) {
    int dx = 0;
    while ((dx + 1) * (dx + 1) + dy * dy <= r * r + r) ++dx;
    int ix = -1;
    const int ri = r - 1;
    if (dy * dy <= ri * ri + ri) {
      ix = 0;
      while ((ix + 1) * (ix + 1) + dy * dy <= ri * ri + ri) ++ix;
    }
    if (ix < 0) {
      g.Rect(cx - dx, cy + dy, 2 * dx + 1, 1);
    } else {
      g.Rect(cx - dx, cy + dy, dx - ix, 1);
      g.Rect(cx + ix + 1, cy + dy, dx - ix, 1);
    }
  }
}

// one 7-segment digit, w x h, stroke t (the 1 has a flag and a foot so every digit fills the same cell)
static constexpr uint8_t kSegments[10] = { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };

template <typename G>
BEATSONG_UI void DrawDigit(G &g, int x, int y, int w, int h, int t, int d) {
  const int mid = (h - t) / 2;
  if (d == 1) {
    const int sx = x + (w - t) / 2;
    g.Rect(sx, y, t, h);
    g.Rect(x + 1, y, sx - x - 1, t);
    g.Rect(x, y + h - t, w, t);
    return;
  }
  const uint8_t s = kSegments[d % 10];
  if (s & 0x01) g.Rect(x, y, w, t);
  if (s & 0x02) g.Rect(x + w - t, y, t, mid + t);
  if (s & 0x04) g.Rect(x + w - t, y + mid, t, h - mid);
  if (s & 0x08) g.Rect(x, y + h - t, w, t);
  if (s & 0x10) g.Rect(x, y + mid, t, h - mid);
  if (s & 0x20) g.Rect(x, y, t, mid + t);
  if (s & 0x40) g.Rect(x, y + mid, w, t);
}

// "bar:beat:quarter": 3 bar digits (right-aligned), 1 beat digit, 1 quarter digit
BEATSONG_UI int CounterWidth(int w, int gap, int colon) { return 5 * w + 6 * gap + 2 * colon; }

template <typename G>
BEATSONG_UI void DrawCounter(G &g, int x, int top, int w, int h, int t, int gap, int colon, int bar, int beat, int quarter) {
  const int digits[3] = { bar / 100 % 10, bar / 10 % 10, bar % 10 };
  const int first = bar >= 100 ? 0 : (bar >= 10 ? 1 : 2);
  for (int i = 0; i < 3; ++i, x += w + gap)
    if (i >= first) DrawDigit(g, x, top, w, h, t, digits[i]);
  const int pad = h / 4;
  for (int field = 0; field < 2; ++field) {
    g.Rect(x, top + pad, colon, colon);
    g.Rect(x, top + h - pad - colon, colon, colon);
    x += colon + gap;
    DrawDigit(g, x, top, w, h, t, field == 0 ? beat : quarter);
    x += w + gap;
  }
}

// four phrase boxes: finished phrases filled, the current one blinks, later ones empty (current < 0: all empty)
template <typename G>
BEATSONG_UI void DrawPhraseBoxes(G &g, int x, int y, int w, int h, int gap, int current, bool blink_on) {
  for (int i = 0; i < 4; ++i, x += w + gap) {
    if (i < current || (i == current && blink_on)) {
      g.Rect(x, y, w, h);
    } else {
      g.Rect(x, y, w, 1);
      g.Rect(x, y + h - 1, w, 1);
      g.Rect(x, y + 1, 1, h - 2);
      g.Rect(x + w - 1, y + 1, 1, h - 2);
    }
  }
}
}  // namespace beatsong

class Beats : public HemisphereApplet {
public:
  enum BeatsCursor { C_PERF, C_BEAT, C_DROP, C_PHR, C_PFILL, C_PDROP, C_PNEXT, C_CHG, C_T2, C_CV1, C_CV2, C_OUT1, C_OUT2, C_SH1, C_SH2,
                     C_STEP, C_HIT, C_LOAD, C_PAGE, C_FILL, MAX_CURSOR = C_FILL };
  // The rows are shown on four pages. The Page row is first on every page; turn it to change page.
  enum BeatsPage { PG_PLAY, PG_SONG, PG_JACK, PG_HAND, PG_LAST = PG_HAND };
  static constexpr uint8_t kPageLen[4] = { 5, 6, 8, 4 };
  static constexpr uint8_t kPageRow[4][8] = {
    { C_PAGE, C_DROP, C_BEAT, C_FILL, C_PERF },                                         // Play
    { C_PAGE, C_PHR, C_PFILL, C_PDROP, C_PNEXT, C_CHG },                                // Song
    { C_PAGE, C_OUT1, C_OUT2, C_SH1, C_SH2, C_CV1, C_CV2, C_T2 },                       // Jack
    { C_PAGE, C_STEP, C_HIT, C_LOAD },                                                  // Hand
  };
  enum BeatsPerf { P_PLAY, P_FILL, P_KICK, P_BREAK, P_LAST = P_BREAK };
  enum BeatsVoice { V_KICK, V_SNARE, V_CLOSED, V_OPEN, V_LAST = V_OPEN };
  enum { SLOT_FILL = 3, SLOT_HAND = 4, SLOT_LAST = SLOT_HAND };
  enum BeatsT2 { T2_NEXT, T2_FILL, T2_RESET, T2_LAST = T2_RESET };
  enum BeatsCv { CV_OFF, CV_BEAT, CV_DROP, CV_FILL, CV_LAST = CV_FILL };

  static constexpr int kBar = 16;                   // steps in one pattern
  static constexpr int kWrap = 32;                  // the step counter wraps here (8, 16 and 32 all divide it)
  static constexpr int kSongWrap = 960;             // the bar counter wraps here (3 digits; 4 phrases of 4, 8 or 16 bars divide it)
  static constexpr int kGateHigh = 2 * ONE_OCTAVE;  // CV gate goes high above 2V
  static constexpr int kGateLow = (3 * ONE_OCTAVE) / 2;  // and low again below 1.5V
  static constexpr int kBeatSpan = 5 * ONE_OCTAVE;  // Beat CV: 0 to 5V split into five zones

  const char *applet_name() { return "Beats"; }
  const uint8_t *applet_icon() { return PhzIcons::drumMap; }

  void Start();
  void Reset() { reset_req = true; }       // the internal clock started: the next clock is bar 1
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
  uint8_t beat_i = 0;                      // the beat you picked (0..3)
  uint8_t chg_i = 1;                       // switch point every 8, 16 or 32 steps
  uint8_t drop_i = 0;                      // 0 Off, 1 A, 2 B, 3 A+B  (the value is also the jack mask: bit 0 = A, bit 1 = B)
  uint8_t t2_i = T2_NEXT;
  uint8_t cv_tgt[2] = { CV_BEAT, CV_DROP };
  uint8_t out_v[2] = { V_KICK, V_SNARE };    // the voice each jack plays
  int8_t shift[2] = { 0, 0 };                // each jack's pattern moved along the bar: -8 (earlier) .. +7 (later)
  uint16_t hand[2] = { kHandKick, kHandSnare };  // the drawn beat: kick, snare (bit n = step n + 1)
  uint8_t phr_i = 0;                       // song: phrase length Off, 4, 8, 16 bars
  uint8_t pfill_i = 0;                     // song: Fill on the last bar of each phrase
  uint8_t pdrop_i = 0;                     // song: kick out for the last Off, 1, 2, 4 bars of each phrase
  uint8_t pnext_i = 0;                     // song: next beat on every new phrase
  // (Perf is not saved: loading a preset puts it back to Play)
  uint8_t perf_i = P_PLAY;                 // live move, takes hold on the next bar line: Play, Fill, Kick out, Break
  uint8_t page_i = PG_PLAY;                // the page of rows you are on (not saved: always starts on Play)
  uint8_t fill_i = 0;                      // the Fill row: Off or On, a held fill that takes hold at the next switch point (not saved)

  // ---- editing the drawn beat (not saved) ----
  uint8_t step_i = 0;                      // step being edited, 0..15
  uint8_t load_i = 0;                      // last Load choice, shown on screen

  // ---- what is playing ----
  uint8_t pos = 0;                         // the next step to play, 0..31
  uint8_t play_s = 255;                    // the step just played (0..15), 255 = none yet
  uint8_t cur_beat = 0;                    // beat in use since the last switch point
  uint8_t cur_drop = 0;                    // non-zero while anything is dropped (for the DROP flag)
  uint8_t cur_dm = 0;                      // jacks the Drop row has silenced: bit 0 = A, bit 1 = B
  uint8_t cur_dl = 0;                      // the song layer / Perf: 0 none, 1 the kick voice out, 2 everything out
  bool cur_fill = false;                   // the fill beat is playing because of a Fill request
  uint16_t mask[4] = {0, 0, 0, 0};         // 16 step patterns, one per voice: kick, snare, closed hat, open hat

  // ---- requests waiting for the next switch point ----
  uint8_t base_beat = 0;                   // the beat chosen at the last switch point (a Fill bar plays over it)
  bool man_fill = false;                   // the Fill you asked for (trigger input 2 or CV) is playing
  uint8_t man_drop = 0;                    // the Drop you asked for (Drop row or CV): a jack mask 0..3
  uint16_t bars = 0;                       // bars since the downbeat, 0-based
  bool song_run = false;                   // a bar has started since the last Reset
  bool song_first = true;                  // still in the first bar: a new phrase doesn't move the beat yet
  bool s_fill = false, s_drop = false;     // the song layer's Fill bar and kick-out bars
  bool p_fill = false;                     // Perf as it stood at the last bar line
  uint8_t p_drop = 0;                      //   (0 none, 1 kick out, 2 all out)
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
    case T2_NEXT: beat_i = NextBeat(beat_i); break;
    case T2_FILL: fill_once = true; break;
    case T2_RESET: reset_req = true; break;
    }
  }

  // Flor, Funk, Brk, Hand, Flor ... (Fill is for Fill)
  static uint8_t NextBeat(uint8_t b) { return b == 0 ? 1 : (b == 1 ? 2 : (b == 2 ? SLOT_HAND : 0)); }
  int PhraseBars() const { return phr_i ? (2 << phr_i) : 0; }        // 0 (Off), 4, 8 or 16
  int DropBars() const { return pdrop_i == 3 ? 4 : pdrop_i; }       // 0, 1, 2 or 4
  bool SongPage() const { return (cursor >= C_PHR && cursor <= C_PNEXT) || (cursor == C_PAGE && page_i == PG_SONG); }
  // which page a row lives on (the Page row is on the page you are on) and where it sits in that page's list
  int RowPage(int c) const {
    if (c == C_PAGE) return page_i;
    for (int p = 0; p < 4; ++p) for (int i = 1; i < kPageLen[p]; ++i) if (kPageRow[p][i] == c) return p;
    return page_i;
  }
  int RowIndex(int p, int c) const { for (int i = 0; i < kPageLen[p]; ++i) if (kPageRow[p][i] == c) return i; return 0; }

  // ---- what the next switch point will do ----
  int WantBeat() const { return BClamp(beat_i + cv_beat, 0, SLOT_LAST); }
  bool WantFill() const { return fill_once || cv_fill || fill_i; }
  int PendingBeat() const { return (WantFill() || s_fill || p_fill) ? int(SLOT_FILL) : WantBeat(); }
  int PendingDrop() const { return cv_drop ? (drop_i ? drop_i : 3) : drop_i; }   // a Drop gate with Drop Off silences both

  // ---- the clock ----
  void Step() {
    if (reset_req) {
      pos = 0; bars = 0; song_run = false; song_first = true; s_fill = s_drop = false;
      reset_req = false;
    }
    const int s = pos % kBar;
    bool full = (pos % ChgLen()) == 0;     // a switch point: take up everything that is waiting
    bool part = false;                     // the song layer changed Fill or Drop on this bar line
    if (s == 0) {
      if (song_run) bars = (bars + 1) % kSongWrap;
      SongBar(full, part);
      PerfBar(part);
      song_run = true;
      song_first = false;
    }
    if (full || part) Apply(full);
    ForEachChannel(ch) {
      if (Dropped(ch)) continue;                                  // dropped: stay quiet
      if ((JackMask(ch) >> s) & 1u) ClockOut(ch);
    }
    play_s = s;
    pos = (pos + 1) % kWrap;
  }

  // a bar line: the song layer decides this bar's Fill and kick-out, and a new phrase may move to the next beat
  void SongBar(bool &full, bool &part) {
    const int pb = PhraseBars();
    bool f = false, d = false;
    if (pb) {
      const int bip = bars % pb;                                  // bar in the phrase, 0-based
      if (bip == 0 && !song_first && pnext_i) { beat_i = NextBeat(beat_i); full = true; }
      f = pfill_i && bip == pb - 1;
      const int dl = DropBars() < pb ? DropBars() : pb - 1;       // bar 1 of a phrase always has its kick
      d = dl > 0 && bip >= pb - dl;
    }
    if (f != s_fill || d != s_drop) { s_fill = f; s_drop = d; part = true; }
  }

  // a bar line: Perf takes hold (a Fill, a kick out or a break lasts until you turn Perf back to Play)
  void PerfBar(bool &part) {
    const bool f = perf_i == P_FILL;
    const uint8_t d = perf_i == P_KICK ? 1 : (perf_i == P_BREAK ? 2 : 0);
    if (f != p_fill || d != p_drop) { p_fill = f; p_drop = d; part = true; }
  }

  // take up the waiting changes. full = a switch point (new beat, Fill, Drop); otherwise only the song layer's own
  // Fill and kick-out change, over the beat that is already playing
  void Apply(bool full) {
    if (full) {
      base_beat = WantBeat();
      man_fill = WantFill();
      fill_once = false;
      man_drop = PendingDrop();
    }
    cur_fill = man_fill || s_fill || p_fill;
    cur_beat = cur_fill ? int(SLOT_FILL) : base_beat;
    uint8_t l = s_drop ? 1 : 0;
    if (p_drop > l) l = p_drop;
    cur_dm = man_drop;
    cur_dl = l;
    cur_drop = (cur_dm || cur_dl) ? 1 : 0;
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
  // the Drop row silences jack A, B or both; the song layer's kick-out silences the kick voice, a Perf break everything
  bool Dropped(int ch) const { return ((cur_dm >> ch) & 1) || cur_dl == 2 || (cur_dl == 1 && out_v[ch] == V_KICK); }

  // ---- drawing (all FLASHMEM, see below) ----
  void Box(int x, int y, int w, int h) const { graphics.drawRect(x + (full_ ? 0 : gfx_offset), y, w, h); }
  void Hollow(int x, int y, int w, int h) const {
    Box(x, y, w, h);
    graphics.clearRect(x + 1 + (full_ ? 0 : gfx_offset), y + 1, w - 2, h - 2);
  }
  bool Editing() const { return cursor == C_STEP || cursor == C_HIT; }
  int HitAt(int s) const { return ((hand[0] >> s) & 1) | (((hand[1] >> s) & 1) << 1); }
  void LoadHand(int k);
  void DrawGrid(int x0, int y0, int stride, int cw, int ch_h, int gap) const;
  void DrawRows() const;
  void DrawSong();
  void ValueStr(int c, char *buf) const;
  struct Painter {
    const Beats *a;
    __attribute__((always_inline)) void Rect(int x, int y, int w, int h) { if (w > 0 && h > 0) a->Box(x, y, w, h); }
  };
};
constexpr uint8_t Beats::kPageLen[4];
constexpr uint8_t Beats::kPageRow[4][8];

// ---------------------------------------------------------------------------------------

FLASHMEM void Beats::Start() {
  pos = 0;
  play_s = 255;
  cur_fill = false;
  fill_once = reset_req = false;
  bars = 0; song_run = false; song_first = true; s_fill = s_drop = false;
  perf_i = P_PLAY; p_fill = false; p_drop = 0; fill_i = 0; page_i = PG_PLAY;
  Apply(true);   // show (and be ready to play) the chosen beat from the first clock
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
  case C_PERF: perf_i = BClamp(perf_i + direction, 0, P_LAST); break;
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
  case C_PHR: phr_i = BClamp(phr_i + direction, 0, 3); break;
  case C_PFILL: pfill_i = BClamp(pfill_i + direction, 0, 1); break;
  case C_PDROP: pdrop_i = BClamp(pdrop_i + direction, 0, 3); break;
  case C_PNEXT: pnext_i = BClamp(pnext_i + direction, 0, 1); break;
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
// Bits 46..57: Out1 (2 bits), Out2 (2 bits, stored as voice XOR 1), Sh1 and Sh2 (4 bits each, two's complement).
// Bits 58..63 (new): the song layer: Phr (2), PFil (1), PNxt (1), PDrp (2).
// Every one of them is 0 in a preset saved before they existed, and 0 means Kick, Snare, no shift, no song: the old behaviour.
FLASHMEM uint64_t Beats::OnDataRequest() {
  uint64_t data = 0;
  Pack(data, PackLocation{0, 2}, beat_i & 3);
  Pack(data, PackLocation{2, 2}, chg_i);
  Pack(data, PackLocation{4, 2}, drop_i == 2 ? 3 : (drop_i == 3 ? 2 : drop_i));   // old presets: 1 Kick -> A, 2 All -> A+B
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
  Pack(data, PackLocation{58, 2}, phr_i);
  Pack(data, PackLocation{60, 1}, pfill_i);
  Pack(data, PackLocation{61, 1}, pnext_i);
  Pack(data, PackLocation{62, 2}, pdrop_i);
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
  phr_i = BClamp(Unpack(data, PackLocation{58, 2}), 0, 3);
  pfill_i = BClamp(Unpack(data, PackLocation{60, 1}), 0, 1);
  pnext_i = BClamp(Unpack(data, PackLocation{61, 1}), 0, 1);
  pdrop_i = BClamp(Unpack(data, PackLocation{62, 2}), 0, 3);
  if (Unpack(data, PackLocation{45, 1})) {
    hand[0] = Unpack(data, PackLocation{13, 16}) & 0xFFFFu;
    hand[1] = Unpack(data, PackLocation{29, 16}) & 0xFFFFu;
  } else {
    hand[0] = kHandKick;
    hand[1] = kHandSnare;
  }
  load_i = 0;
  fill_once = false;
  bars = 0; song_run = false; song_first = true; s_fill = s_drop = false;
  perf_i = P_PLAY; p_fill = false; p_drop = 0; fill_i = 0;   // Perf and Fill are not saved: a loaded preset starts at Play
  Apply(true);   // a preset takes hold at once, not at the next switch point
}

// ---- screens ----

FLASHMEM void Beats::ValueStr(int c, char *buf) const {
  const char *s = "";
  switch (c) {
  case C_PERF: s = kBeatPerfLbl[perf_i]; break;
  case C_PAGE: s = kBeatPageLbl[page_i]; break;
  case C_FILL: s = kBeatOnLbl[fill_i]; break;
  case C_BEAT: s = kBeatName[WantBeat()]; break;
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
  case C_PHR: s = kBeatPhrLbl[phr_i]; break;
  case C_PFILL: s = kBeatOnLbl[pfill_i]; break;
  case C_PDROP: s = kBeatPDropLbl[pdrop_i]; break;
  case C_PNEXT: s = kBeatOnLbl[pnext_i]; break;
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
  if (SongPage()) {
    DrawSong();
    DrawRows();
    return;
  }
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
    } else if (PhraseBars() && song_run) {
      char b3[8];              // bar in the phrase, e.g. 3/8
      snprintf(b3, 8, "%d/%d", int(bars % PhraseBars()) + 1, PhraseBars());
      gfxPrint(32, 33, b3);
    }
  }
  DrawRows();
}

// two parameter rows under the grid: the cursor picks a pair. Pairs run (Perf, Beat), (Drop, Phr) ... (Sh2 alone), then
// (Step, Hit) and (Load alone) for the Hand beat.
FLASHMEM void Beats::DrawRows() const {
  const int pg = RowPage(cursor);
  const int n = kPageLen[pg];
  const int idx = RowIndex(pg, cursor);
  // the Page row stands alone; the rows after it go two to a screen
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
    // x 56..72 on the top row belongs to the frame's own icon, so these start at 76
    if (cur_drop) {
      graphics.setPrintPos(76, 2);
      graphics.print("DROP");
    }
    if (cur_fill) {
      graphics.setPrintPos(104, 2);
      graphics.print("FILL");
    }
  }

  if (SongPage()) {
    DrawSong();
  } else {
    // the two rows: one per jack (K S C or O), then the playhead
    ForEachChannel(ch) {
      const char lt[2] = { Editing() ? "KS"[ch] : kBeatVoiceLetter[out_v[ch]], 0 };
      graphics.setPrintPos(0, 20 + ch * 15);
      graphics.print(lt);
    }
    DrawGrid(9, 19, 7, 6, 10, 5);
  }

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

// The song page (cursor on Phr, PFil, PDrp or PNxt): bar : beat : quarter in big digits, the four beat marks and the
// four phrase boxes (the one you are in blinks, finished ones are filled), after the BeatCount applet.
// Half screen: the area above the two parameter rows. Full screen: the whole space under the readout.
FLASHMEM void Beats::DrawSong() {
  Painter p{this};
  const int pb = PhraseBars();
  const int cur_phr = (song_run && pb) ? int((bars / pb) % 4) : -1;
  const int st = play_s < kBar ? play_s : 0;
  const int beat = st / 4, quarter = st % 4;
  const int shown = song_run ? bars + 1 : 1;
  char buf[8];
  if (pb && song_run) snprintf(buf, 8, "%d/%d", int(bars % pb) + 1, pb);
  else strcpy(buf, "--");

  if (!full_) {
    beatsong::DrawPhraseBoxes(p, 1, 14, 6, 7, 1, cur_phr, CursorBlink());
    gfxPrint(32, 14, buf);
    const int w = 6, gap = 2, colon = 2;
    beatsong::DrawCounter(p, (64 - beatsong::CounterWidth(w, gap, colon)) / 2, 24, w, 11, 2, gap, colon, shown, beat + 1, quarter + 1);
    for (int i = 0; i < 4; ++i) {
      if (song_run && i == beat) Box(12 + i * 10, 37, 6, 3);
      else Box(12 + i * 10, 38, 6, 1);
    }
    return;
  }

  // full screen
  const int w = 9, gap = 2, colon = 2;
  beatsong::DrawCounter(p, 4, 16, w, 19, 2, gap, colon, shown, beat + 1, quarter + 1);
  for (int i = 0; i < 4; ++i) {
    const int cx = 12 + i * 16;
    if (song_run && i == beat) beatsong::FillCircle(p, cx, 43, st % 4 == 0 ? 5 : 4);
    else beatsong::RingCircle(p, cx, 43, 4);
  }
  beatsong::DrawPhraseBoxes(p, 74, 16, 11, 9, 3, cur_phr, CursorBlink());
  graphics.setPrintPos(74, 29);
  graphics.print("Bar ");
  graphics.print(buf);
  // which of the song moves are on
  static const char *const tag[3] = { "Fl", "Dr", "Nx" };
  const bool on[3] = { pfill_i != 0 && pb != 0, pdrop_i != 0 && pb != 0, pnext_i != 0 && pb != 0 };
  for (int k = 0; k < 3; ++k) {
    const int x = 75 + k * 18;
    graphics.setPrintPos(x, 40);
    graphics.print(tag[k]);
    if (on[k]) graphics.invertRect(x - 1, 39, 13, 9);
  }
}
