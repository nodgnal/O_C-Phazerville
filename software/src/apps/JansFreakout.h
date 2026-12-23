// Jan's Freakout - full-page Phazerville app for the O.R.N.8 (Teensy 4.1).
// An 8-output clocked source, all outputs +-10 V. Every lane has a TYPE:
//   TRIG  drum triggers (fixed-length pulse, accents, 3PO or Euclid patterns)
//   GATE  note gates for a VCO/VCA (width, accents, 303-style ties)
//   CV    LFOs, envelopes, random, or a PITCH melody through a firmware scale
// Patterns are Euclid presets or TB-3PO style (seed, density, accent, slide).
// A lane can FOLLOW another lane, so a PITCH lane plays the notes of a GATE lane.
// The 8 CV inputs can each steer one setting of one lane (or all lanes), with an
// attenuverter (-200..+200 %) and an offset, on the CV page.
//
// Drop this file and JF_Engine.h into software/src/apps/ and register it in
// apps/_config.h (see NOTES.md).
//
// Inputs:  trigger 1 = external clock (when SYNC = EXT), trigger 2 = reset,
//          CV 1-8 = modulation sources (see the CV page).
// Outputs: 1-8 = lanes 1-8.
//
// Controls:
//   left encoder turn   select lane (lane page) / select setting (global page)
//   right encoder turn  move cursor over the lane's settings, or change the
//                       value while editing
//   right encoder press start / stop editing the highlighted setting
//   left encoder press  mute / unmute the selected lane
//   UP press            run / stop
//   DOWN press          cycle LANE page -> CV page -> GLOBAL page
// Seed bank: every lane keeps 4 seeds (A-D). BK picks one, CP copies the current seed to
// another bank, BANK on the global page switches every lane at once. A switch lands on the
// first step of the next pass of the pattern.

#include "HSApplication.h"
#include "JF_Engine.h"

// App version, shown on the GLOBAL page. Bump it with every change you flash.
// (Separate from kVersion below, which is the save-data format.)
#define JF_APP_VERSION "6.2"

// FLASHMEM: screen, menu and save code runs from flash, keeping the fast RAM (RAM1)
// for the 60 us tick. Never on Controller() or anything the engine calls each tick.
static_assert(OC_CORE_TIMER_RATE == jf::kTickMicros, "JF_Engine assumes a 60 us tick");

// bytes saved: version + bpm(2) + sync + ppqn + 8 lanes * 41 + 8 CV slots * 4
static constexpr size_t JF_LANE_BYTES = 41;
static constexpr size_t JF_SLOT_BYTES = 4;
static constexpr size_t JF_STORAGE_SIZE = 5 + jf::kLanes * JF_LANE_BYTES + jf::kLanes * JF_SLOT_BYTES;

// The firmware keeps one quantizer per output. Lane N uses quantizer N, so every
// lane has its own scale and root, and scales are the same ones Hemisphere uses.
static int32_t JF_PitchFn(int lane, int note) { return HS::QuantizerLookup(lane, note); }

OC_APP_CLASS(AppJansFreakout, TWOCCS("JF"), "Jan's Freakout", "JansFreakout"),
  public HSApplication {
public:
  OC_APP_INTERFACE_DECLARE(AppJansFreakout, JF_STORAGE_SIZE);

  // Every lane setting. Which ones show depends on the lane's type (see BuildList).
  enum LaneParam : int8_t {
    P_TYPE, P_SHAPE, P_FOLLOW, P_RATIO, P_WIDTH, P_LEVEL, P_OFFSET, P_PHASE, P_PROB,
    P_SRC, P_EUCLID, P_STEPS, P_PULSES, P_ROT, P_DENS, P_ACC, P_TIE, P_LOOP, P_SEED,
    P_RANGE, P_TRANS, P_OCT, P_SLEW, P_SCALE, P_ROOT, P_DRIFT, P_LOCK, P_BANK, P_COPY, P_OCTJ, P_REPEAT, P_BIAS, P_MUTE,
    P_COUNT
  };
  enum GlobalParam : int8_t { G_BPM, G_SYNC, G_PPQN, G_KIT, G_LOAD, G_RESET, G_BANK, G_COUNT };

  enum Page : int8_t { PAGE_LANE, PAGE_CV, PAGE_GLOBAL, PAGE_COUNT };
  enum CvParam : int8_t { C_TARGET, C_PARAM, C_ATTEN, C_OFFSET, C_COUNT };

  static constexpr uint8_t kVersion = 6;      // 2 to 5 still load

  FLASHMEM void Start() {
    engine.pitch_fn = &JF_PitchFn;
    engine.default_scale = OC::Scales::SCALE_SEMI;          // chromatic
    engine.acid_scale = OC::Scales::SCALE_SEMI + 6;         // natural minor (AEOL)
    engine.Init();
    ApplyScales();
    UpdateRange();
  }

  FLASHMEM void Resume() {
    ApplyScales();            // other apps may have changed the quantizers meanwhile
    UpdateRange();
  }

  void Controller() {
    // Trigger 2 resets first, so a reset and clock arriving together land on position 0.
    if (Clock(1)) engine.ResetPosition();
    if (engine.ext_sync && Clock(0)) engine.ExtPulse();
    // raw CV in pitch units (1536 per volt), straight from the ADC. The firmware's own input
    // map is bypassed on purpose: this app does its own attenuverter and offset.
    for (int ch = 0; ch < jf::kLanes; ++ch) engine.cv_in[ch] = HS::frame.In(ch);
    engine.Tick();
    for (int ch = 0; ch < jf::kLanes; ++ch) Out(ch, engine.out[ch]);
  }

  FLASHMEM void View() const {
    gfxHeader("JANS FREAKOUT");
    if (engine.ext_sync) {
      gfxPos(84, 1);
      gfxPrint("EXT x");
      gfxPrint((int)engine.ext_ppqn);
    } else {
      gfxPos(84, 1);
      gfxPrint(engine.bpm10 / 10);
      gfxPrint(".");
      gfxPrint(engine.bpm10 % 10);
    }
    // run / stop. The firmware font has no '|', so stop is drawn as two bars.
    if (engine.running) gfxPrint(122, 1, ">");
    else { gfxRect(122, 2, 2, 6); gfxRect(125, 2, 2, 6); }

    if (page == PAGE_CV) { DrawCvStrip(); DrawCvParams(); return; }
    DrawLaneStrip();
    if (page == PAGE_GLOBAL) DrawGlobal(); else DrawLaneParams();
  }

  // ---- UI --------------------------------------------------------------
  FLASHMEM void OnEncoderL(int dir) {
    if (page == PAGE_CV) {
      cv_sel = constrain(cv_sel + (dir > 0 ? 1 : -1), 0, jf::kLanes - 1);
    } else if (page == PAGE_GLOBAL) {
      gcursor = constrain(gcursor + (dir > 0 ? 1 : -1), 0, G_COUNT - 1);
    } else {
      const int keep = CurrentParam();
      lane_sel = constrain(lane_sel + (dir > 0 ? 1 : -1), 0, jf::kLanes - 1);
      RefindCursor(keep);
    }
    isEditing = false;
  }

  FLASHMEM void OnEncoderR(int dir) {
    if (EditMode()) {
      if (page == PAGE_CV) EditCv(cv_cursor, dir);
      else if (page == PAGE_GLOBAL) EditGlobal(gcursor, dir);
      else EditLane(CurrentParam(), dir);
    } else if (page == PAGE_CV) {
      cv_cursor = constrain(cv_cursor + (dir > 0 ? 1 : -1), 0, C_COUNT - 1);
    } else if (page == PAGE_LANE) {
      int8_t list[P_COUNT];
      const int n = BuildList(lane_sel, list);
      cursor = constrain(cursor + (dir > 0 ? 1 : -1), 0, n - 1);
    } else {
      gcursor = constrain(gcursor + (dir > 0 ? 1 : -1), 0, G_COUNT - 1);
    }
    ResetCursor();
  }

  FLASHMEM void OnPressR() {
    if (page == PAGE_CV) { CursorToggle(); return; }
    if (page == PAGE_GLOBAL) {
      if (gcursor == G_LOAD) {
        engine.LoadKit(kit_sel);
        ApplyScales();
        engine.ResetPosition();
        RefindCursor(P_TYPE);
        return;
      }
      if (gcursor == G_RESET) { engine.ResetPosition(); return; }
      CursorToggle();
      return;
    }
    if (CurrentParam() == P_MUTE) {
      engine.lane[lane_sel].mute ^= 1;
      return;
    }
    if (CurrentParam() == P_COPY) {                       // first press picks the bank, second copies
      if (isEditing) { engine.CopySeedTo(lane_sel, copy_to); isEditing = false; }
      else { copy_to = (int8_t)((engine.lane[lane_sel].bank + 1) & 3); CursorToggle(); }
      return;
    }
    if (CurrentParam() == P_LOCK) {                       // one press, no edit mode
      engine.lane[lane_sel].lock ^= 1;
      return;
    }
    CursorToggle();
  }

  FLASHMEM void OnPressL() {
    if (page == PAGE_LANE) engine.lane[lane_sel].mute ^= 1;
  }

  FLASHMEM void OnPressUp() {
    engine.running = !engine.running;
  }

  FLASHMEM void OnPressDown() {
    page = (int8_t)((page + 1) % PAGE_COUNT);       // LANE -> CV -> GLOBAL -> LANE
    isEditing = false;
  }

  // ---- which settings does this lane show? --------------------------------------
  // This is the point of lane types: a trigger lane never shows scales, a pitch
  // lane never shows trigger length, and a lane that follows another does not show
  // timing or pattern settings it does not use.
  FLASHMEM int BuildList(int l, int8_t *o) const {
    const jf::LaneSettings &s = engine.lane[l];
    const bool fol = engine.LeaderOf(l) != l;
    const bool pitch = s.type == jf::TYPE_CV && s.shape == jf::SHAPE_PITCH;
    int n = 0;
    o[n++] = P_TYPE;
    if (s.type == jf::TYPE_CV) o[n++] = P_SHAPE;
    if (!fol) o[n++] = P_RATIO;
    if (pitch) {
      o[n++] = P_RANGE; o[n++] = P_BIAS; o[n++] = P_REPEAT; o[n++] = P_OCTJ;
      o[n++] = P_TRANS; o[n++] = P_OCT; o[n++] = P_SLEW;
      o[n++] = P_SCALE; o[n++] = P_ROOT; o[n++] = P_OFFSET;
    } else {
      o[n++] = P_WIDTH; o[n++] = P_LEVEL;
      if (s.type == jf::TYPE_CV) o[n++] = P_OFFSET;
    }
    if (!fol) {
      o[n++] = P_SRC;
      if (s.src == jf::SRC_EUCLID) { o[n++] = P_EUCLID; o[n++] = P_STEPS; o[n++] = P_PULSES; o[n++] = P_ROT; }
      else { o[n++] = P_DENS; o[n++] = P_STEPS; o[n++] = P_ROT; }
      if (s.type != jf::TYPE_CV) o[n++] = P_ACC;
      if (s.type != jf::TYPE_CV || pitch) o[n++] = P_TIE;
      o[n++] = P_PHASE; o[n++] = P_PROB; o[n++] = P_LOOP; o[n++] = P_BANK; o[n++] = P_SEED; o[n++] = P_COPY;
      if (s.src == jf::SRC_3PO) o[n++] = P_DRIFT;
      o[n++] = P_LOCK;
    }
    o[n++] = P_FOLLOW;
    o[n++] = P_MUTE;
    return n;
  }

private:
  jf::Engine engine;
  int8_t lane_sel = 0;
  int8_t cursor = 0;              // index into the lane's visible settings
  int8_t gcursor = 0;
  int8_t kit_sel = 0;
  int8_t copy_to = 1;             // CP: which bank the current seed is copied to
  static constexpr const char *kBankNames[4] = { "A", "B", "C", "D" };
  int8_t page = PAGE_LANE;
  int8_t cv_sel = 0;              // which CV input the CV page edits
  int8_t cv_cursor = 0;

  static constexpr uint8_t kPpqnList[] = {1, 2, 4, 8, 12, 24, 48};
  static constexpr int kPpqnCount = sizeof(kPpqnList) / sizeof(kPpqnList[0]);

  FLASHMEM void UpdateRange() {
    engine.raw_per_volt = 1536;                 // 128 per semitone * 12
    engine.out_min = HEMISPHERE_MIN_CV;         // the real DAC range of this hardware
    engine.out_max = HEMISPHERE_MAX_CV;
  }

  FLASHMEM void ApplyScale(int i) {
    const jf::LaneSettings &l = engine.lane[i];
    HS::QuantizerConfigure(i, l.scale, 0xffff);
    HS::SetRootNote(i, l.root);
    engine.ScaleChanged(i);
  }
  FLASHMEM void ApplyScales() {
    for (int i = 0; i < jf::kLanes; ++i) ApplyScale(i);
  }

  FLASHMEM int CurrentParam() const {
    int8_t list[P_COUNT];
    const int n = BuildList(lane_sel, list);
    return list[constrain((int)cursor, 0, n - 1)];
  }

  // After the list changes (new lane, new type), put the cursor back on the same
  // setting if the new list has it, otherwise on the first row.
  FLASHMEM void RefindCursor(int param) {
    int8_t list[P_COUNT];
    const int n = BuildList(lane_sel, list);
    int found = 0;
    for (int k = 0; k < n; ++k) if (list[k] == param) { found = k; break; }
    cursor = found;
  }

  // ---- editing ----------------------------------------------------------
  FLASHMEM void EditLane(int p, int dir) {
    jf::LaneSettings &l = engine.lane[lane_sel];
    jf::LaneState &st = engine.st[lane_sel];
    const int step = dir > 0 ? 1 : -1;
    switch (p) {
      case P_TYPE:
        engine.SetType(lane_sel, l.type + step);
        RefindCursor(P_TYPE);
        break;
      case P_SHAPE:
        l.shape = constrain(l.shape + dir, 0, jf::SHAPE_COUNT - 1);
        if (l.shape == jf::SHAPE_PITCH) ApplyScale(lane_sel);
        break;
      case P_FOLLOW: {
        int f = constrain(l.follow + dir, 0, jf::kLanes);
        if (f == lane_sel + 1) f += step;                  // can't follow itself
        l.follow = (uint8_t)constrain(f, 0, jf::kLanes);
        st.resync = true;
        RefindCursor(P_FOLLOW);
      } break;
      case P_RATIO:  engine.SetRatio(lane_sel, l.ratio + dir); break;
      case P_WIDTH:  l.width  = constrain(l.width + dir, 1, 100); break;
      case P_LEVEL:  l.level  = constrain(l.level + dir, -100, 100); break;
      case P_OFFSET: l.offset = constrain(l.offset + dir, -100, 100); break;
      case P_PHASE:  l.phase  = constrain(l.phase + dir, 0, 99); st.resync = true; break;
      case P_PROB:   l.prob   = constrain(l.prob + dir, 0, 100); break;
      case P_SRC:
        l.src = (uint8_t)constrain(l.src + step, 0, jf::SRC_COUNT - 1);
        if (l.src == jf::SRC_3PO) { if (l.steps == 0) { l.steps = 16; l.pulses = 0; l.rot = 0; } }
        else engine.ApplyPreset(lane_sel, l.preset);       // back to the euclid preset (OFF = every step)
        RefindCursor(P_SRC);
        break;
      case P_EUCLID: engine.ApplyPreset(lane_sel, l.preset + step); break;
      case P_STEPS:
        if (l.src == jf::SRC_3PO) {                         // pattern length 1..32
          const int len = constrain((l.steps ? l.steps : 16) + dir, 1, 32);
          l.steps = (uint8_t)len;
          if (l.rot >= len) l.rot = 0;
        } else {
          engine.SetEuclid(lane_sel, l.steps + dir, l.pulses, l.rot);
        }
        break;
      case P_PULSES: engine.SetEuclid(lane_sel, l.steps, l.pulses + dir, l.rot); break;
      case P_ROT:
        if (l.src == jf::SRC_3PO) l.rot = (uint8_t)constrain(l.rot + dir, 0, (l.steps ? l.steps : 16) - 1);
        else engine.SetEuclid(lane_sel, l.steps, l.pulses, l.rot + dir);
        break;
      case P_DENS:   l.density = (uint8_t)constrain(l.density + dir, 0, 14); break;
      case P_ACC:    l.accent  = (uint8_t)constrain(l.accent + dir, 0, 100); break;
      case P_TIE:    l.tie     = (uint8_t)constrain(l.tie + dir, 0, 100); break;
      case P_LOOP:   l.loop    = constrain(l.loop + dir, 0, 32); break;
      case P_SEED:   l.seed    = (uint16_t)(l.seed + dir); break;
      case P_BANK:   engine.SelectBank(lane_sel, l.bank + step); break;
      case P_COPY:   copy_to = (int8_t)constrain(copy_to + step, 0, 3); break;
      case P_RANGE:  l.range   = (uint8_t)constrain(l.range + dir, 0, 24); break;
      case P_TRANS:  l.trans   = (int8_t)constrain(l.trans + dir, -24, 24); break;
      case P_OCT:    l.oct     = (int8_t)constrain(l.oct + dir, -3, 3); break;
      case P_SLEW:   l.slew    = (uint8_t)constrain(l.slew + dir, 0, 100); break;
      case P_OCTJ:   l.octj    = (uint8_t)constrain(l.octj + dir, 0, 100); break;
      case P_REPEAT: l.repeat  = (uint8_t)constrain(l.repeat + dir, 0, 100); break;
      case P_BIAS:   l.bias    = (uint8_t)constrain(l.bias + dir, 0, 100); break;
      case P_SCALE:
        l.scale = (uint8_t)constrain(l.scale + step, 0, OC::Scales::NUM_SCALES - 1);
        ApplyScale(lane_sel);
        break;
      case P_ROOT:
        l.root = (uint8_t)((l.root + 12 + step) % 12);
        ApplyScale(lane_sel);
        break;
      case P_DRIFT:  l.drift   = (uint8_t)constrain(l.drift + dir, 0, 100); break;
      case P_LOCK:   l.lock    = dir > 0 ? 1 : 0; break;
      case P_MUTE:   l.mute    = dir > 0 ? 1 : 0; break;
      default: break;
    }
  }

  FLASHMEM void EditCv(int p, int dir) {
    jf::ModSlot &m = engine.mod[cv_sel];
    const int step = dir > 0 ? 1 : -1;
    switch (p) {
      case C_TARGET: m.target = (uint8_t)constrain(m.target + step, 0, jf::kModTargetAll); break;
      case C_PARAM:  m.param  = (uint8_t)constrain(m.param + step, 0, jf::JM_COUNT - 1); break;
      case C_ATTEN:  m.atten  = (int8_t)constrain(m.atten + dir, -40, 40); break;     // 5 % per click
      case C_OFFSET: m.offset = (int8_t)constrain(m.offset + dir, -20, 20); break;
      default: break;
    }
  }

  FLASHMEM void EditGlobal(int p, int dir) {
    switch (p) {
      case G_BPM:  engine.SetBpm10(engine.bpm10 + dir * (abs(dir) > 1 ? 10 : 1)); break;
      case G_SYNC:
        engine.ext_sync = dir > 0;
        engine.StopExt();
        break;
      case G_PPQN: {
        int i = 0;
        for (int k = 0; k < kPpqnCount; ++k) if (kPpqnList[k] == engine.ext_ppqn) i = k;
        i = constrain(i + (dir > 0 ? 1 : -1), 0, kPpqnCount - 1);
        engine.ext_ppqn = kPpqnList[i];
        engine.StopExt();
      } break;
      case G_KIT:  kit_sel = (int8_t)constrain(kit_sel + (dir > 0 ? 1 : -1), 0, jf::Engine::kNumKits - 1); break;
      case G_BANK: {                                      // every lane to the same bank: a scene change
        const int b = constrain(engine.lane[0].bank + (dir > 0 ? 1 : -1), 0, 3);
        for (int i = 0; i < jf::kLanes; ++i) engine.SelectBank(i, b);
      } break;
      default: break;
    }
  }

  // ---- drawing ----------------------------------------------------------
  FLASHMEM void DrawLaneStrip() const {
    for (int i = 0; i < jf::kLanes; ++i) {
      const jf::LaneSettings &l = engine.lane[i];
      const int x = i * 16;
      gfxPos(x + 2, 12);
      if (l.mute) gfxPrint("-"); else gfxPrint(i + 1);
      // type letter: T trigger, G gate, C cv, P pitch
      const char *tl = l.type == jf::TYPE_TRIG ? "T" : l.type == jf::TYPE_GATE ? "G" :
                       (l.shape == jf::SHAPE_PITCH ? "P" : "C");
      gfxPrint(x + 9, 12, tl);
      // level meter: bar from the centre, +-10 V = +-6 px
      const int mid = x + 8;
      int len = engine.out[i] * 6 / 15360;
      len = constrain(len, -6, 6);
      if (len >= 0) gfxRect(mid, 22, len + 1, 4); else gfxRect(mid + len, 22, -len, 4);
      gfxPixel(mid, 21);
      if (i == lane_sel && page != PAGE_CV && page != PAGE_GLOBAL) gfxInvert(x + 1, 11, 14, 16);
    }
  }

  FLASHMEM void PrintRatio(const jf::Ratio &r) const {
    if (r.den == 1) { gfxPrint("x"); gfxPrint((int)r.num); }
    else if (r.num == 1) { gfxPrint("/"); gfxPrint((int)r.den); }
    else { gfxPrint((int)r.num); gfxPrint(":"); gfxPrint((int)r.den); }
  }

  // which CV-steerable setting (if any) a lane setting is
  FLASHMEM static int ModOf(int p) {
    switch (p) {
      case P_DENS: return jf::JM_DENSITY;  case P_RANGE: return jf::JM_RANGE;
      case P_PROB: return jf::JM_PROB;     case P_LEVEL: return jf::JM_LEVEL;
      case P_OFFSET: return jf::JM_OFFSET; case P_WIDTH: return jf::JM_WIDTH;
      case P_SLEW: return jf::JM_SLEW;     case P_ACC: return jf::JM_ACCENT;
      case P_TIE: return jf::JM_TIE;       case P_PULSES: return jf::JM_PULSES;
      case P_SEED: return jf::JM_SEED;     case P_BANK: return jf::JM_BANK;
      case P_OCTJ: return jf::JM_OCTJ;     case P_REPEAT: return jf::JM_REPEAT;
      case P_BIAS: return jf::JM_BIAS;
      default: return -1;
    }
  }

  FLASHMEM void DrawLaneParam(int idx, int p, int x, int y) const {
    // a setting moved by CV shows its live value, marked with *
    const int mp = ModOf(p);
    const bool moved = mp >= 0 && ((engine.modded[lane_sel] >> mp) & 1);
    const jf::LaneSettings &l = moved ? engine.eff[lane_sel] : engine.lane[lane_sel];
    static const char *const names[P_COUNT] = {
      "TY", "SH", "FL", "RT", "WD", "LV", "OF", "PH", "PB",
      "SR", "EU", "ST", "PL", "RO", "DN", "AC", "TI", "LP", "SD",
      "RG", "TR", "OC", "SL", "SC", "RN", "DR", "LK", "BK", "CP", "OJ", "RP", "BI", "MU"
    };
    static const char *const notes[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    gfxPos(x, y);
    gfxPrint(p == P_WIDTH && l.type == jf::TYPE_TRIG ? "TL" : names[p]);
    gfxPrint(" ");
    if (moved) gfxPrint("*");                           // moved by CV (the font has no ~)
    switch (p) {
      case P_TYPE:   gfxPrint(jf::kTypeNames[l.type]); break;
      case P_SHAPE:  gfxPrint(jf::kShapeNames[l.shape]); break;
      case P_FOLLOW: if (l.follow) gfxPrint((int)l.follow); else gfxPrint("OFF"); break;
      case P_RATIO:  PrintRatio(jf::kRatios[l.ratio]); break;
      case P_WIDTH:  gfxPrint((int)l.width); if (l.type == jf::TYPE_TRIG) gfxPrint("ms"); break;
      case P_LEVEL:  gfxPrint((int)l.level); break;
      case P_OFFSET: gfxPrint((int)l.offset); break;
      case P_PHASE:  gfxPrint((int)l.phase); break;
      case P_PROB:   gfxPrint((int)l.prob); break;
      case P_SRC:    gfxPrint(jf::kSrcNames[l.src]); break;
      case P_EUCLID: gfxPrint(jf::kEuclid[l.preset].name); break;
      case P_STEPS:  gfxPrint((int)(l.steps ? l.steps : (l.src == jf::SRC_3PO ? 16 : 0))); break;
      case P_PULSES: gfxPrint((int)l.pulses); break;
      case P_ROT:    gfxPrint((int)l.rot); break;
      case P_DENS: {                                      // shown as -7..+7, like TB-3PO
        const int d = (int)l.density - 7;
        if (d > 0) gfxPrint("+");
        gfxPrint(d);
      } break;
      case P_ACC:    gfxPrint((int)l.accent); break;
      case P_TIE:    gfxPrint((int)l.tie); break;
      case P_LOOP:   if (l.loop) gfxPrint((int)l.loop); else gfxPrint("OFF"); break;
      case P_SEED:   gfxPrint((int)l.seed); break;
      case P_RANGE:  gfxPrint((int)l.range); break;
      case P_TRANS:  if (l.trans > 0) gfxPrint("+"); gfxPrint((int)l.trans); break;
      case P_OCT:    if (l.oct > 0) gfxPrint("+"); gfxPrint((int)l.oct); break;
      case P_SLEW:   gfxPrint((int)l.slew); break;
      case P_OCTJ:   gfxPrint((int)l.octj); gfxPrint("%"); break;
      case P_REPEAT: gfxPrint((int)l.repeat); gfxPrint("%"); break;
      case P_BIAS:   gfxPrint((int)l.bias); gfxPrint("%"); break;
      case P_SCALE:  gfxPrint(OC::scale_names_short[l.scale]); break;
      case P_ROOT:   gfxPrint(notes[l.root % 12]); break;
      case P_DRIFT:  gfxPrint((int)l.drift); gfxPrint("%"); break;
      case P_LOCK:   gfxPrint(l.lock ? "ON" : "OFF"); break;
      case P_BANK: {                                      // A, or A>B while a switch waits for the next pass
        const int playing = engine.PlayingBank(lane_sel);
        const int want = l.bank & 3;
        if (playing != want) { gfxPrint(kBankNames[playing]); gfxPrint(">"); }
        gfxPrint(kBankNames[want & 3]);
      } break;
      case P_COPY:
        if (EditMode() && idx == cursor) { gfxPrint(">"); gfxPrint(kBankNames[copy_to]); }
        else gfxPrint("-");
        break;
      case P_MUTE:   gfxPrint(l.mute ? "ON" : "OFF"); break;
      default: break;
    }
    if (idx == cursor && (!EditMode() || CursorBlink())) gfxInvert(x - 1, y - 1, 62, 9);
  }

  FLASHMEM void DrawLaneParams() const {
    // 4 rows x 2 columns visible; the window follows the cursor.
    int8_t list[P_COUNT];
    const int n = BuildList(lane_sel, list);
    const int total_rows = (n + 1) / 2;
    const int cur = constrain((int)cursor, 0, n - 1);
    int top = constrain(cur / 2 - 1, 0, total_rows > 3 ? total_rows - 3 : 0);
    DrawPattern();
    for (int r = 0; r < 3; ++r) {
      for (int c = 0; c < 2; ++c) {
        const int idx = (top + r) * 2 + c;
        if (idx < n) DrawLaneParam(idx, list[idx], 1 + c * 64, 39 + r * 8);
      }
    }
  }

  // ---- pattern view (y 29..37) -----------------------------------------------------------
  // Each lane type draws the way it sounds. A follower shows its leader's steps in its own style.
  //   TRIG   drum-machine pads in groups of 4: filled = hit, empty = rest, line above = accent,
  //          frame = the current step, a small bar between pads = a tie (it adds a hit)
  //   GATE   the gate trace: each pulse is WD long, a tie stays high into the next step,
  //          accents rise higher; a dot under every 4th step, a bar under the current one
  //   PITCH  bars as tall as the note (scale degree 0..RG), a line above = octave up,
  //          a line below = octave down, a short bar off the top = slide into the next note,
  //          a thick baseline under the current step
  //   CV     (other shapes) blocks and dots
  // Steps are 8 px wide up to 16 steps, 5 px up to 24, 4 px up to 32.
  static int CellW(int len) { return len <= 16 ? 8 : (len <= 24 ? 5 : 4); }
  static int CellX(int len) { return len <= 24 ? 1 : 0; }

  FLASHMEM void DrawPattern() const {
    uint32_t g, a, t; int len, pos;
    if (!engine.PatternOf(lane_sel, g, a, t, len, pos) || len < 1) return;
    const jf::LaneSettings &l = engine.eff[lane_sel];
    uint32_t snd = 0;                                     // a step sounds if gated, or the step before tied
    for (int k = 0; k < len; ++k) {
      const int prev = k == 0 ? len - 1 : k - 1;
      if (((g >> k) & 1) || ((t >> prev) & 1)) snd |= 1u << k;
    }
    a &= snd;
    pos %= len;
    if (l.type == jf::TYPE_TRIG) DrawPads(snd, a, t, len, pos);
    else if (l.type == jf::TYPE_GATE) DrawTrace(snd, a, t & snd, len, pos, l.width);
    else if (l.shape == jf::SHAPE_PITCH) DrawNotes(snd, t & snd, len, pos, l.range);
    else DrawBlocks(g, a, t, len, pos);
  }

  FLASHMEM void DrawPads(uint32_t snd, uint32_t a, uint32_t t, int len, int pos) const {
    // 16 steps: 6 px pads, 1 px apart, 4 px between groups. 24: 4 px pads. 32: 3 px pads, no groups.
    const int step = len <= 16 ? 7 : (len <= 24 ? 5 : 4);
    const int gap = len <= 16 ? 4 : (len <= 24 ? 1 : 0);
    const int pw = step - 1, x0 = len <= 16 ? 2 : (len <= 24 ? 1 : 0);
    for (int k = 0; k < len; ++k) {
      const int x = x0 + k * step + (k / 4) * gap;
      if ((snd >> k) & 1) gfxRect(x, 31, pw, 6); else gfxFrame(x, 31, pw, 6);
      if ((a >> k) & 1) gfxRect(x, 29, pw, 1);
      if (((t >> k) & 1) && ((snd >> k) & 1) && k + 1 < len) gfxRect(x + pw, 33, 1, 2);
      if (k == pos) gfxFrame(x - 1, 30, pw + 2, 8);
    }
  }

  FLASHMEM void DrawTrace(uint32_t snd, uint32_t a, uint32_t held, int len, int pos, int width) const {
    const int w = CellW(len), x0 = CellX(len), lo = 36;
    auto top = [&](int k) { return ((a >> k) & 1) ? 29 : 32; };
    int in_hi = ((held >> (len - 1)) & 1) ? top(len - 1) : -1;   // level carried in from the last step
    for (int k = 0; k < len; ++k) {
      const int x = x0 + k * w;
      if (k % 4 == 0) gfxPixel(x, 37);
      if (k == pos) gfxRect(x, 37, w - 1, 1);
      if (!((snd >> k) & 1)) { gfxRect(x, lo, w, 1); in_hi = -1; continue; }
      const int hi = top(k);
      if (in_hi < 0) gfxRect(x, hi, 1, lo - hi + 1);            // rise
      else if (in_hi != hi) gfxRect(x, hi < in_hi ? hi : in_hi, 1, (hi > in_hi ? hi - in_hi : in_hi - hi) + 1);
      if ((held >> k) & 1) { gfxRect(x, hi, w, 1); in_hi = hi; continue; }   // tie: stay high
      int pw = w * width / 100;
      pw = pw < 1 ? 1 : (pw > w - 1 ? w - 1 : pw);
      gfxRect(x, hi, pw, 1);
      gfxRect(x + pw - 1, hi, 1, lo - hi + 1);                  // fall
      gfxRect(x + pw - 1, lo, w - pw + 1, 1);
      in_hi = -1;
    }
  }

  FLASHMEM void DrawNotes(uint32_t snd, uint32_t held, int len, int pos, int range) const {
    const int w = CellW(len), x0 = CellX(len);
    const int bw = w >= 8 ? 4 : w - 1;
    gfxRect(x0, 36, w * len, 1);                                // baseline
    for (int k = 0; k < len; ++k) {
      const int x = x0 + k * w, xb = x + (w - bw) / 2;
      if (k == pos) gfxRect(x, 37, w - 1, 1);
      int deg = 0, jump = 0;
      if (!((snd >> k) & 1) || !engine.StepNote(lane_sel, k, deg, jump)) continue;
      const int h = 1 + (range > 0 ? deg * 5 / range : 0);     // 1..6 px
      gfxRect(xb, 36 - h, bw, h);
      if (jump > 0) gfxRect(xb, 29, bw, 1);
      if (jump < 0) gfxRect(xb, 37, bw, 1);
      if ((held >> k) & 1) gfxRect(xb + bw, 36 - h, x + w - xb - bw, 1);   // slide into the next note
    }
  }

  FLASHMEM void DrawBlocks(uint32_t g, uint32_t a, uint32_t t, int len, int pos) const {
    const int w = len <= 16 ? 8 : 4;
    for (int k = 0; k < len; ++k) {
      const int x = 1 + k * w;
      if ((g >> k) & 1) {
        gfxRect(x, ((a >> k) & 1) ? 29 : 31, w - 2, ((a >> k) & 1) ? 7 : 5);
        if ((t >> k) & 1) gfxRect(x + w - 2, 33, 2, 1);
      } else if ((t >> (k == 0 ? len - 1 : k - 1)) & 1) {
        gfxRect(x, 33, w - 2, 1);
      } else {
        gfxPixel(x + w / 2 - 1, 34);
      }
    }
    const int px = 1 + pos * w;
    gfxRect(px, 37, w - 2, 1);
  }


  // ---- CV page ------------------------------------------------------------
  FLASHMEM void PrintTarget(int t) const {
    if (t == 0) gfxPrint("OFF");
    else if (t == jf::kModTargetAll) gfxPrint("ALL");
    else { gfxPrint("L"); gfxPrint(t); }
  }

  FLASHMEM void DrawCvStrip() const {
    for (int i = 0; i < jf::kLanes; ++i) {
      const jf::ModSlot &m = engine.mod[i];
      const int x = i * 16;
      gfxPos(x + 2, 12);
      gfxPrint(i + 1);
      // assigned inputs get a filled square, unused ones an empty one
      if (m.target == 0) { gfxLine(x + 10, 13, x + 13, 13); gfxLine(x + 10, 16, x + 13, 16); gfxPixel(x + 10, 14); gfxPixel(x + 10, 15); gfxPixel(x + 13, 14); gfxPixel(x + 13, 15); }
      else gfxRect(x + 10, 13, 4, 4);
      const int mid = x + 8;                              // live input: +-5 V = +-6 px
      int len = engine.cv_in[i] * 6 / (5 * 1536);
      len = constrain(len, -6, 6);
      if (len >= 0) gfxRect(mid, 22, len + 1, 4); else gfxRect(mid + len, 22, -len, 4);
      gfxPixel(mid, 21);
      if (i == cv_sel) gfxInvert(x + 1, 11, 14, 16);
    }
  }

  FLASHMEM void DrawCvCell(int c, int x, int y) const {
    const jf::ModSlot &m = engine.mod[cv_sel];
    gfxPos(x, y);
    switch (c) {
      case C_TARGET: gfxPrint("TG "); PrintTarget(m.target); break;
      case C_PARAM:  gfxPrint("PM "); gfxPrint(jf::kModInfo[m.param < jf::JM_COUNT ? m.param : 0].name); break;
      case C_ATTEN:  gfxPrint("AT "); gfxPrint((int)m.atten * 5); gfxPrint("%"); break;
      case C_OFFSET: gfxPrint("OS "); gfxPrint((int)m.offset * 5); gfxPrint("%"); break;
      default: break;
    }
    if (c == cv_cursor && (!EditMode() || CursorBlink())) gfxInvert(x - 1, y - 1, 62, 9);
  }

  FLASHMEM void DrawCvParams() const {
    const jf::ModSlot &m = engine.mod[cv_sel];
    DrawCvCell(C_TARGET, 1, 31);  DrawCvCell(C_PARAM, 65, 31);
    DrawCvCell(C_ATTEN, 1, 39);   DrawCvCell(C_OFFSET, 65, 39);
    // what it is doing: knob value > live value
    gfxPos(1, 47);
    if (m.target == 0) {
      gfxPrint("NOT USED");
    } else {
      const int l = m.target == jf::kModTargetAll ? 0 : m.target - 1;
      if (m.target == jf::kModTargetAll) gfxPrint("ALL "); else { gfxPrint("L"); gfxPrint(m.target); gfxPrint(" "); }
      gfxPrint(jf::kModInfo[m.param < jf::JM_COUNT ? m.param : 0].name);
      gfxPrint(" ");
      gfxPrint(engine.KnobValue(l, m.param));
      gfxPrint(">");
      gfxPrint(engine.LiveValue(l, m.param));
    }
    // the input in volts, to help patching
    const int tv = engine.cv_in[cv_sel] * 10 / 1536;
    gfxPos(1, 55);
    gfxPrint("IN ");
    if (tv < 0) gfxPrint("-"); else gfxPrint("+");
    gfxPrint(abs(tv) / 10); gfxPrint("."); gfxPrint(abs(tv) % 10); gfxPrint("V");
  }

  FLASHMEM void DrawGlobal() const {
    for (int g = 0; g < G_COUNT; ++g) {
      int x = 1, y = 31 + (g < 4 ? g : 3) * 8;
      if (g == G_LOAD) { x = 76; y = 31 + 3 * 8; }
      if (g == G_RESET) { x = 76; y = 31; }
      if (g == G_BANK) { x = 76; y = 39; }
      gfxPos(x, y);
      switch (g) {
        case G_BPM:   gfxPrint("BPM  "); gfxPrint(engine.bpm10 / 10); gfxPrint("."); gfxPrint(engine.bpm10 % 10); break;
        case G_SYNC:  gfxPrint("SYNC "); gfxPrint(engine.ext_sync ? "EXT" : "INT"); break;
        case G_PPQN:  gfxPrint("PPQN "); gfxPrint((int)engine.ext_ppqn); break;
        case G_KIT:   gfxPrint("KIT "); gfxPrint((int)kit_sel + 1); gfxPrint(" "); gfxPrint(jf::Engine::KitName(kit_sel)); break;
        case G_LOAD:  gfxPrint("LOAD"); break;
        case G_RESET: gfxPrint("RESET"); break;
        case G_BANK: {
          gfxPrint("BANK ");
          bool same = true;
          for (int i = 1; i < jf::kLanes; ++i) same &= engine.lane[i].bank == engine.lane[0].bank;
          gfxPrint(same ? kBankNames[engine.lane[0].bank & 3] : "*");
        } break;
        default: break;
      }
      const int w = g == G_KIT ? 70 : (g == G_LOAD ? 28 : (g == G_RESET ? 32 : (g == G_BANK ? 44 : 70)));
      if (g == gcursor && (!EditMode() || CursorBlink())) gfxInvert(x - 1, y - 1, w, 9);
    }
    gfxPrint(76, 47, "v" JF_APP_VERSION);                // app version
  }
};

constexpr uint8_t AppJansFreakout::kPpqnList[];
constexpr const char *AppJansFreakout::kBankNames[4];

FLASHMEM void AppJansFreakout::Init() {
  BaseStart();
}

FLASHMEM size_t AppJansFreakout::SaveAppData(util::StreamBufferWriter &s) const {
  uint8_t ver = kVersion;
  int16_t bpm = (int16_t)engine.bpm10;
  uint8_t sync = engine.ext_sync ? 1 : 0;
  uint8_t ppqn = engine.ext_ppqn;
  s.Write(ver); s.Write(bpm); s.Write(sync); s.Write(ppqn);
  for (int i = 0; i < jf::kLanes; ++i) {
    const jf::LaneSettings &l = engine.lane[i];
    s.Write(l.shape); s.Write(l.ratio); s.Write(l.width); s.Write(l.level);
    s.Write(l.offset); s.Write(l.phase); s.Write(l.prob); s.Write(l.steps);
    s.Write(l.pulses); s.Write(l.rot); s.Write(l.preset); s.Write(l.loop);
    s.Write(l.seed); s.Write(l.mute);
    s.Write(l.type); s.Write(l.src); s.Write(l.density); s.Write(l.accent);
    s.Write(l.tie); s.Write(l.range); s.Write(l.trans); s.Write(l.oct);
    s.Write(l.slew); s.Write(l.follow); s.Write(l.scale); s.Write(l.root);
    s.Write(l.drift); s.Write(l.lock);
    for (int b = 0; b < 4; ++b) { uint16_t v = engine.BankSeed(i, b); s.Write(v); }
    s.Write(l.bank);
    s.Write(l.octj); s.Write(l.repeat); s.Write(l.bias);
  }
  for (int i = 0; i < jf::kLanes; ++i) {
    const jf::ModSlot &m = engine.mod[i];
    s.Write(m.target); s.Write(m.param); s.Write(m.atten); s.Write(m.offset);
  }
  return s.written();
}

FLASHMEM size_t AppJansFreakout::RestoreAppData(util::StreamBufferReader &s) {
  uint8_t ver = s.Read<uint8_t>();
  if (ver < 2 || ver > kVersion) return s.read();       // blank or unknown data: keep the defaults

  int16_t bpm = 1200; s.Read(bpm);
  uint8_t sync = s.Read<uint8_t>();
  uint8_t ppqn = s.Read<uint8_t>();
  engine.SetBpm10(bpm);
  engine.ext_sync = sync != 0;
  engine.ext_ppqn = 1;
  for (int k = 0; k < kPpqnCount; ++k) if (kPpqnList[k] == ppqn) engine.ext_ppqn = ppqn;

  for (int i = 0; i < jf::kLanes; ++i) {
    jf::LaneSettings &l = engine.lane[i];
    uint8_t shape = s.Read<uint8_t>(), ratio = s.Read<uint8_t>(), width = s.Read<uint8_t>();
    int8_t level = s.Read<int8_t>(), offset = s.Read<int8_t>();
    uint8_t phase = s.Read<uint8_t>(), prob = s.Read<uint8_t>();
    uint8_t steps = s.Read<uint8_t>(), pulses = s.Read<uint8_t>(), rot = s.Read<uint8_t>();
    uint8_t preset = s.Read<uint8_t>(), loop = s.Read<uint8_t>();
    uint16_t seed = 1; s.Read(seed);
    uint8_t mute = s.Read<uint8_t>();
    uint8_t type = s.Read<uint8_t>(), src = s.Read<uint8_t>(), density = s.Read<uint8_t>();
    uint8_t accent = s.Read<uint8_t>(), tie = s.Read<uint8_t>(), range = s.Read<uint8_t>();
    int8_t trans = s.Read<int8_t>(), oct = s.Read<int8_t>();
    uint8_t slew = s.Read<uint8_t>(), follow = s.Read<uint8_t>();
    uint8_t scale = s.Read<uint8_t>(), root = s.Read<uint8_t>();
    uint8_t drift = 0, lock = 0;
    if (ver >= 4) { drift = s.Read<uint8_t>(); lock = s.Read<uint8_t>(); }
    uint16_t seeds[4] = { seed, (uint16_t)(seed + 1009), (uint16_t)(seed + 2018), (uint16_t)(seed + 3027) };
    uint8_t bank = 0;
    if (ver >= 5) { for (int b = 0; b < 4; ++b) s.Read(seeds[b]); bank = s.Read<uint8_t>() & 3; }
    uint8_t octj = 0, repeat = 0, bias = 0;
    if (ver >= 6) { octj = s.Read<uint8_t>(); repeat = s.Read<uint8_t>(); bias = s.Read<uint8_t>(); }
    // never trust stored data: clamp everything
    l.type   = type < jf::TYPE_COUNT ? type : (uint8_t)jf::TYPE_CV;
    l.shape  = shape < jf::SHAPE_COUNT ? shape : 0;
    if (l.type != jf::TYPE_CV) l.shape = jf::SHAPE_GATE;          // only CV lanes have shapes
    l.ratio  = ratio < jf::kNumRatios ? ratio : jf::FindRatio(1, 1);
    l.width  = constrain(width, 1, 100);
    l.level  = constrain(level, -100, 100);
    l.offset = constrain(offset, -100, 100);
    l.phase  = phase < 100 ? phase : 0;
    l.prob   = prob <= 100 ? prob : 100;
    l.steps  = steps <= 32 ? steps : 0;
    l.pulses = pulses <= l.steps ? pulses : l.steps;
    l.rot    = ((l.steps > 0 && rot < l.steps) || rot == 0) ? rot : 0;
    l.preset = preset < jf::kNumEuclid ? preset : jf::kEuclidCustom;
    l.loop   = loop <= 32 ? loop : 0;
    l.seed   = seed;
    l.mute   = mute ? 1 : 0;
    l.src    = src < jf::SRC_COUNT ? src : (uint8_t)jf::SRC_EUCLID;
    l.density = density <= 14 ? density : 7;
    l.accent = accent <= 100 ? accent : 0;
    l.tie    = tie <= 100 ? tie : 0;
    l.range  = range <= 24 ? range : 7;
    l.trans  = constrain(trans, -24, 24);
    l.oct    = constrain(oct, -3, 3);
    l.slew   = slew <= 100 ? slew : 40;
    l.follow = (follow <= jf::kLanes && follow != i + 1) ? follow : 0;
    l.scale  = scale < OC::Scales::NUM_SCALES ? scale : (uint8_t)OC::Scales::SCALE_SEMI;
    l.root   = root < 12 ? root : 0;
    l.drift  = drift <= 100 ? drift : 0;
    l.lock   = lock ? 1 : 0;
    for (int b = 0; b < 4; ++b) l.seeds[b] = seeds[b];
    l.bank   = bank;
    l.octj   = octj <= 100 ? octj : 0;
    l.repeat = repeat <= 100 ? repeat : 0;
    l.bias   = bias <= 100 ? bias : 0;
    l.seed   = seeds[bank];               // SD always shows the selected bank's seed
  }
  for (int i = 0; i < jf::kLanes; ++i) {
    jf::ModSlot &m = engine.mod[i];
    m = jf::ModSlot();                                   // version 2 data has no CV slots
    if (ver >= 3) {
      uint8_t target = s.Read<uint8_t>(), param = s.Read<uint8_t>();
      int8_t atten = s.Read<int8_t>(), offset = s.Read<int8_t>();
      m.target = target <= jf::kModTargetAll ? target : 0;
      m.param  = param < jf::JM_COUNT ? param : 0;
      m.atten  = constrain(atten, -40, 40);
      m.offset = constrain(offset, -20, 20);
    }
  }
  ApplyScales();
  engine.ResetPosition();
  cursor = 0;
  return s.read();
}

void AppJansFreakout::Process(OC::IOFrame *ioframe) {
  BaseController(ioframe);
}

FLASHMEM void AppJansFreakout::HandleAppEvent(OC::AppEvent event) {
  if (event == OC::APP_EVENT_RESUME) Resume();
}

void AppJansFreakout::Loop() {
}

FLASHMEM void AppJansFreakout::GetIOConfig(OC::IOConfig &ioconfig) const {
  ioconfig.digital_inputs[0].set("Clock");
  ioconfig.digital_inputs[1].set("Reset");
  static const char *const kCvNames[jf::kLanes] = { "Mod 1", "Mod 2", "Mod 3", "Mod 4", "Mod 5", "Mod 6", "Mod 7", "Mod 8" };
  for (int i = 0; i < jf::kLanes; ++i) ioconfig.cv[i].set(kCvNames[i]);
  for (int i = 0; i < jf::kLanes; ++i)
    ioconfig.outputs[i].set_printf(OC::OUTPUT_MODE_PITCH, "Lane %d", i + 1);
}

void AppJansFreakout::DrawDebugInfo() const { }

FLASHMEM void AppJansFreakout::DrawMenu() const { BaseView(); }

FLASHMEM void AppJansFreakout::DrawScreensaver() const { BaseScreensaver(); }

FLASHMEM void AppJansFreakout::HandleButtonEvent(const UI::Event &event) {
  if (UI::EVENT_BUTTON_PRESS == event.type) {
    switch (event.control) {
      case OC::CONTROL_BUTTON_L:    OnPressL(); break;
      case OC::CONTROL_BUTTON_R:    OnPressR(); break;
      case OC::CONTROL_BUTTON_UP:   OnPressUp(); break;
      case OC::CONTROL_BUTTON_DOWN: OnPressDown(); break;
      default: break;
    }
  }
}

FLASHMEM void AppJansFreakout::HandleEncoderEvent(const UI::Event &event) {
  if (OC::CONTROL_ENCODER_L == event.control) OnEncoderL(event.value);
  else if (OC::CONTROL_ENCODER_R == event.control) OnEncoderR(event.value);
}
