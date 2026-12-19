// Beats: four ready-made kick + snare beats for live techno, played with EuclidX maths.
//
// Every beat is a pair of Euclidean patterns (Length, Fill, Rotate, Padding: the same four numbers
// EuclidX uses, run through the same EuclideanPattern() function), one for the kick and one for the snare:
//
//   1 Flor  four to the floor  kick 16/4/0        snare 16/2/4
//   2 Funk  Funky Drummer      kick 14/4/0 pad 2  snare 16/2/4
//   3 Brk   spaced break       kick 16/3/0        snare 16/2/4
//   4 Fill  kick floor + roll  kick 16/4/0        snare 16/7/0
//
// trigger input 1: clock (one step per pulse, 16 steps make a bar)
// trigger input 2: Next beat, Fill, or Reset (setting Trg2)
// CV 1 / CV 2: assignable (Beat = 0..5V moves up the beats from the one you picked, Drop = gate, Fill = gate)
// Out 1: kick trigger     Out 2: snare trigger
//
// Nothing changes in the middle of a bar: a new beat, a Drop or a Fill waits for the next switch point,
// which is every 8, 16 or 32 steps (setting Chg). The pattern itself always stays on the 16 step bar grid.
//
// Only Controller, Step, Apply and Rebuild run every tick or step, so only they live in fast memory.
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
static const char *const kBeatName[4] PROGMEM = { "Flor", "Funk", "Brk", "Fill" };
static const char *const kBeatLabel[6] PROGMEM = { "Beat", "Chg", "Drop", "Trg2", "CV1", "CV2" };
static const char *const kBeatDropLbl[3] PROGMEM = { "Off", "Kick", "Both" };
static const char *const kBeatT2Lbl[3] PROGMEM = { "Next", "Fill", "Rst" };
static const char *const kBeatCvLbl[4] PROGMEM = { "Off", "Beat", "Drop", "Fill" };

class Beats : public HemisphereApplet {
public:
  enum BeatsCursor { C_BEAT, C_CHG, C_DROP, C_T2, C_CV1, C_CV2, MAX_CURSOR = C_CV2 };
  enum BeatsT2 { T2_NEXT, T2_FILL, T2_RESET, T2_LAST = T2_RESET };
  enum BeatsCv { CV_OFF, CV_BEAT, CV_DROP, CV_FILL, CV_LAST = CV_FILL };

  static constexpr int kBar = 16;                   // steps in one pattern
  static constexpr int kWrap = 32;                  // the step counter wraps here (8, 16 and 32 all divide it)
  static constexpr int kGateHigh = 2 * ONE_OCTAVE;  // CV gate goes high above 2V
  static constexpr int kGateLow = (3 * ONE_OCTAVE) / 2;  // and low again below 1.5V
  static constexpr int kBeatSpan = 5 * ONE_OCTAVE;  // Beat CV: 0 to 5V split into four zones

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
  uint8_t beat_i = 0;                      // the beat you picked (0..3)
  uint8_t chg_i = 1;                       // switch point every 8, 16 or 32 steps
  uint8_t drop_i = 0;                      // 0 Off, 1 Kick, 2 Both
  uint8_t t2_i = T2_NEXT;
  uint8_t cv_tgt[2] = { CV_BEAT, CV_DROP };

  // ---- what is playing ----
  uint8_t pos = 0;                         // the next step to play, 0..31
  uint8_t play_s = 255;                    // the step just played (0..15), 255 = none yet
  uint8_t cur_beat = 0;                    // beat in use since the last switch point
  uint8_t cur_drop = 0;                    // Drop in use since the last switch point
  bool cur_fill = false;                   // the fill beat is playing because of a Fill request
  uint16_t mask[2] = {0, 0};               // 16 step patterns: kick, snare

  // ---- requests waiting for the next switch point ----
  bool fill_once = false;                  // a trigger input 2 pulse asked for one fill
  bool reset_req = false;                  // restart the bar on the next clock
  bool gate_hi[2] = {false, false};
  bool cv_drop = false, cv_fill = false;
  uint8_t cv_beat = 0;                     // Beat CV: 0..3 steps added to the beat you picked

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
        // 0..5V in four zones, added to the beat you picked (so an unpatched jack changes nothing)
        const int z = v <= 0 ? 0 : BClamp((v * 4) / kBeatSpan, 0, 3);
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
    case T2_NEXT: beat_i = beat_i >= 2 ? 0 : beat_i + 1; break;  // Flor, Funk, Brk, Flor ...
    case T2_FILL: fill_once = true; break;
    case T2_RESET: reset_req = true; break;
    }
  }

  // ---- what the next switch point will do ----
  int WantBeat() const { return BClamp(beat_i + cv_beat, 0, 3); }
  bool WantFill() const { return fill_once || cv_fill; }
  int PendingBeat() const { return WantFill() ? 3 : WantBeat(); }
  int PendingDrop() const { return cv_drop ? (drop_i ? drop_i : 2) : drop_i; }

  // ---- the clock ----
  void Step() {
    if (reset_req) { pos = 0; reset_req = false; }
    if ((pos % ChgLen()) == 0) Apply();
    const int s = pos % kBar;
    ForEachChannel(ch) {
      if (cur_drop == 2 || (cur_drop == 1 && ch == 0)) continue;  // dropped: stay quiet
      if ((mask[ch] >> s) & 1u) ClockOut(ch);
    }
    play_s = s;
    pos = (pos + 1) % kWrap;
  }

  // a switch point: take up the waiting beat, Fill and Drop
  void Apply() {
    cur_fill = WantFill();
    fill_once = false;
    cur_beat = cur_fill ? 3 : WantBeat();
    cur_drop = PendingDrop();
    Rebuild();
  }

  void Rebuild() {
    ForEachChannel(ch) {
      const BeatPart &p = ch ? kBeatDef[cur_beat].snare : kBeatDef[cur_beat].kick;
      mask[ch] = EuclideanPattern(p.len, p.fill, p.rot, p.pad) & 0xFFFFu;
    }
  }

  // ---- drawing (all FLASHMEM, see below) ----
  void Box(int x, int y, int w, int h) const { graphics.drawRect(x + (full_ ? 0 : gfx_offset), y, w, h); }
  void Hollow(int x, int y, int w, int h) const {
    Box(x, y, w, h);
    graphics.clearRect(x + 1 + (full_ ? 0 : gfx_offset), y + 1, w - 2, h - 2);
  }
  void DrawGrid(int x0, int y0, int stride, int cw, int ch_h, int gap) const;
  void DrawRows() const;
  void ValueStr(int c, char *buf) const;
};

// ---------------------------------------------------------------------------------------

FLASHMEM void Beats::Start() {
  pos = 0;
  play_s = 255;
  cur_fill = false;
  fill_once = reset_req = false;
  Apply();   // show (and be ready to play) the chosen beat from the first clock
}

FLASHMEM void Beats::SetHelp() {
  //                    "-------" <-- Label size guide
  help[HELP_DIGITAL1] = "Clock";
  help[HELP_DIGITAL2] = t2_i == T2_NEXT ? "Next" : (t2_i == T2_FILL ? "Fill" : "Reset");
  help[HELP_CV1]      = kBeatCvLbl[cv_tgt[0]];
  help[HELP_CV2]      = kBeatCvLbl[cv_tgt[1]];
  help[HELP_OUT1]     = "Kick";
  help[HELP_OUT2]     = "Snare";
  help[HELP_EXTRA1]   = "Enc: Select/Edit";
  help[HELP_EXTRA2]   = "     Parameters";
}

FLASHMEM void Beats::OnEncoderMove(int direction) {
  if (!EditMode()) {
    MoveCursor(cursor, direction, MAX_CURSOR);
    return;
  }
  switch (cursor) {
  case C_BEAT: beat_i = BClamp(beat_i + direction, 0, 3); break;
  case C_CHG: chg_i = BClamp(chg_i + direction, 0, 2); break;
  case C_DROP: drop_i = BClamp(drop_i + direction, 0, 2); break;
  case C_T2: t2_i = BClamp(t2_i + direction, 0, T2_LAST); break;
  case C_CV1: cv_tgt[0] = BClamp(cv_tgt[0] + direction, 0, CV_LAST); break;
  case C_CV2: cv_tgt[1] = BClamp(cv_tgt[1] + direction, 0, CV_LAST); break;
  }
}

// 12 of the 64 saved bits are used.
FLASHMEM uint64_t Beats::OnDataRequest() {
  uint64_t data = 0;
  Pack(data, PackLocation{0, 2}, beat_i);
  Pack(data, PackLocation{2, 2}, chg_i);
  Pack(data, PackLocation{4, 2}, drop_i);
  Pack(data, PackLocation{6, 2}, t2_i);
  Pack(data, PackLocation{8, 2}, cv_tgt[0]);
  Pack(data, PackLocation{10, 2}, cv_tgt[1]);
  return data;
}

FLASHMEM void Beats::OnDataReceive(uint64_t data) {
  beat_i = BClamp(Unpack(data, PackLocation{0, 2}), 0, 3);
  chg_i = BClamp(Unpack(data, PackLocation{2, 2}), 0, 2);
  drop_i = BClamp(Unpack(data, PackLocation{4, 2}), 0, 2);
  t2_i = BClamp(Unpack(data, PackLocation{6, 2}), 0, T2_LAST);
  cv_tgt[0] = BClamp(Unpack(data, PackLocation{8, 2}), 0, CV_LAST);
  cv_tgt[1] = BClamp(Unpack(data, PackLocation{10, 2}), 0, CV_LAST);
  fill_once = false;
  Apply();   // a preset takes hold at once, not at the next switch point
}

// ---- screens ----

FLASHMEM void Beats::ValueStr(int c, char *buf) const {
  const char *s = "";
  switch (c) {
  case C_BEAT: s = kBeatName[WantBeat()]; break;
  case C_CHG: snprintf(buf, 5, "%d", ChgLen()); return;
  case C_DROP: s = kBeatDropLbl[drop_i]; break;
  case C_T2: s = kBeatT2Lbl[t2_i]; break;
  case C_CV1: s = kBeatCvLbl[cv_tgt[0]]; break;
  case C_CV2: s = kBeatCvLbl[cv_tgt[1]]; break;
  }
  strncpy(buf, s, 4);
  buf[4] = 0;
}

// the two 16 step rows (kick on top, snare under it) and the playhead under them
FLASHMEM void Beats::DrawGrid(int x0, int y0, int stride, int cw, int ch_h, int gap) const {
  ForEachChannel(ch) {
    const int y = y0 + ch * (ch_h + gap);
    const bool muted = (cur_drop == 2) || (cur_drop == 1 && ch == 0);
    for (int s = 0; s < kBar; ++s) {
      const int x = x0 + s * stride;
      if ((mask[ch] >> s) & 1u) {
        if (muted) Hollow(x, y, cw, ch_h);
        else Box(x, y, cw, ch_h);
      } else {
        // a single dot marks an empty step
        graphics.setPixel(x + cw / 2 + (full_ ? 0 : gfx_offset), y + ch_h / 2);
      }
    }
  }
  // switch points: a small tick above the kick row
  const int len = ChgLen();
  for (int s = 0; s < kBar; s += (len < kBar ? len : kBar))
    graphics.drawLine(x0 + s * stride + (full_ ? 0 : gfx_offset), y0 - 3, x0 + s * stride + (full_ ? 0 : gfx_offset), y0 - 2);
  // playhead
  if (play_s < kBar) Box(x0 + play_s * stride, y0 + 2 * ch_h + gap + 2, cw, 2);
}

FLASHMEM void Beats::View() {
  full_ = false;
  DrawGrid(0, 16, 4, 3, 5, 2);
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
  DrawRows();
}

// two parameter rows under the grid: the cursor picks a pair
FLASHMEM void Beats::DrawRows() const {
  const int first = cursor & ~1;
  for (int k = 0; k < 2; ++k) {
    const int c = first + k;
    if (c > MAX_CURSOR) break;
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
  if (cur_drop) {
    graphics.setPrintPos(70, 2);
    graphics.print("DROP");
  }
  if (cur_fill) {
    graphics.setPrintPos(100, 2);
    graphics.print("FILL");
  }

  // the two rows: K and S, then the playhead
  graphics.setPrintPos(0, 20); graphics.print("K");
  graphics.setPrintPos(0, 35); graphics.print("S");
  DrawGrid(9, 19, 7, 6, 10, 5);

  // the four beats: the one playing is inverted, the one waiting has an underline
  const int pb = PendingBeat();
  for (int b = 0; b < 4; ++b) {
    const int x = 3 + b * 32;
    graphics.setPrintPos(x, 53);
    graphics.print(kBeatName[b]);
    if (b == cur_beat) graphics.invertRect(x - 2, 51, 28, 10);
    if (b == pb && pb != cur_beat) graphics.drawLine(x - 2, 62, x + 25, 62);
  }
  full_ = false;
}
