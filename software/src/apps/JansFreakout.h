// Copyright (c) 2026 nodgnal
//
// Jan's Freakout, named for Jan.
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

// Jan's Freakout - full-page Phazerville app for the O.R.N.8 (Teensy 4.1).
// An 8-output clocked source, all outputs +-10 V. Every lane has a TYPE:
//   TRIG  drum triggers (fixed-length pulse, accents, 3PO or Euclid patterns)
//   GATE  note gates for a VCO/VCA (width, accents, 303-style ties)
//   CV    LFOs, envelopes, random, or a PITCH melody through a firmware scale
// Patterns are Euclid presets or TB-3PO style (seed, density, accent, slide).
// A lane can FOLLOW another lane, so a PITCH lane plays the notes of a GATE lane.
// The 8 CV inputs can each steer one setting of one lane (or all lanes), with an
// attenuverter (-200..+200 %) and an offset, on the CV page. Each input reads its own jack,
// another jack, or a lane's output (v8.2 lane patching, SR on the CV page: JACK1-8 or LANE1-8),
// and the CV page has ready-made recipes (hold right). In the FX build an input can also steer
// one of the three FX sets (TG FX, v8.3).
//
// Drop this file and JF_Engine.h into software/src/apps/ and register it in
// apps/_config.h (see NOTES.md).
//
// Inputs:  trigger 1 = external clock (when SYNC = EXT), trigger 2 = reset,
//          CV 1-8 = modulation sources (see the CV page).
//          FX build, on every page: trigger 3 = throw, trigger 4 = repeat.
// Outputs: 1-8 = lanes 1-8.
//
// Controls:
//   left encoder turn   select lane (lane pages; SCOPE: the next CV lane) / input (CV page) /
//                       setting (GLOBAL page) / PLAY: see below
//   left encoder press  PLAY: randomise the setting (see below); elsewhere nothing
//   right encoder turn  move cursor over the lane's settings, or change the
//                       value while editing
//   right encoder press start / stop editing the highlighted setting (Lock, Mute, X drop, SCOPE's
//                       NOW LINE / TICK and RESET act at once; LOAD and SAVE ask first: press
//                       again to do it, turn to cancel); PLAY: see below
//   right encoder hold  on the PATTERN page's Seed row: type a seed by number (see below);
//                       on PLAY with the right knob on one lane: put that lane in G1 -> G2 -> no group;
//                       on the CV page: open / close the recipe list (v8.2)
//   left encoder hold   mute / unmute the selected lane (not on PLAY's ALL, G1 or G2)
//   Z press (bolt)      run / stop (stop rewinds every lane to step 1). The app starts stopped.
//   A press (UP)        previous page   } v8.0: one page list, wrapping: PLAY, SOUND, PATTERN,
//   B press (DOWN)      next page       } SCOPE (CV lanes only), MOD, CV, GLOBAL. A long press: nothing.
//                       The app opens on PLAY; header squares show where you are.
//   X press             drop every lane set to "X drop" at once; press again: back on the next bar
//   Y press             PLAY: drop the setting to 0 on the selection, press again: back (v8.0; on
//                       Morph FX only the set showing, v8.3); CV page: undo the last recipe (v8.2);
//                       elsewhere it only cancels typing a seed
//   Y hold              on PLAY only: FREAKOUT, every unlocked lane rolls a new seed on the next bar;
//                       on Morph FX instead all three FX sets to clean, again: back (v8.3)
// PLAY page (v8.0 knobs): the live page. The left turn always picks the setting (Seed, Density,
// Drift, Loop, Probability, Tie, Range, Slide, Repeat, Octave jump, X drop, Energy, Chaos, Space,
// Focus; Range and Focus v8.1, pitch lanes only). A left
// press randomises that setting on the selection, inside musical limits (Seed:
// a roll). The right knob has three jobs: turn = pick lane 1-8, ALL, G1, G2 (the lane is inverted
// in the strip); press = adjust it (the setting name turns inverse, a turn changes the value; Seed:
// right rolls a new random seed, left goes back); press again = back to picking. Hold right (knob
// still) on one lane puts it in G1, then G2, then no group (a lane is in one group at most); a
// grouped lane shows a small 1 or 2 in place of its type letter. Groups are saved (v8.2). On ALL a turn
// moves every lane by the same amount and remembers the shape: a lane pinned at an end comes back
// when you turn back. G1 and G2 (v7.9) work like ALL on just their lanes. A short Y drops the setting
// to 0 on the selection (ALL and groups keep their shape for turning back up); Y again brings it back.
// Macros (v7.9): Energy, Chaos and Space (and Focus, v8.1) move up to three settings at once, 0-100 %
// in 5 % steps, and come back exactly at 0. The amount is not saved; a setting edited elsewhere starts
// it again from 0. CV can move a macro too (v8.1, PM EN CH SP FO on the CV or MOD page): it pushes what
// the lane plays, not the knob settings, so a save keeps the knob sound. A value on PLAY that CV is
// moving on that lane shows a * in front and the played value after it, *40>72% (v8.2); the bars
// keep the knob value with a notch at the played value.
// Seed (PATTERN page, v7.7): edit the Seed row and it works like PLAY: right turn rolls a new random
// seed, left turn goes back through the last 8 (the same history as PLAY). Hold the right encoder on
// the Seed row to type a number: the left encoder picks a digit, the right encoder changes it, a right
// press sets it, B / Y / A cancel. Rolled and typed seeds land on the next bar's 1 (stopped: at once);
// a locked lane refuses both.
// Seed bank: every lane keeps 4 seeds (A-D). BK picks one, CP copies the current seed to
// another bank, BANK on the global page switches every lane at once. A switch lands on the
// next bar's 1.
// FX build (ENABLE_APP_FREAKOUT_FX, Teensy 4.1): an FX page after GLOBAL in the page list, and a
// last PLAY setting, Morph FX, that plays effects on the whole mix. On Morph FX the right knob
// turns the fader, right press = random, right hold = standard, left press = lock, left hold =
// the next set (Morph, Glitch, Chop FX), Y = this set clean / back, hold Y = all three clean / back.
// Controls of both are in fx/NOTES.md.
// Feel (v8.3): GLOBAL Swing for all lanes; per lane Nudge and Humanize (PATTERN page, step lanes),
// Restart and Riser (SOUND page, CV shapes). See JF_Engine.h.
// MIDI (v8.3): SYNC INT / EXT (trigger 1, 4 pulses a beat) / MIDI (MIDI clock in, Start and Stop run
// and stop). MIDI OUT (OFF / TRS / USB / BOTH) sends 24 clocks a beat from the master position,
// Start when Z runs or a reset lands while running, Stop when Z stops.

#include "HSApplication.h"
#include "JF_Engine.h"
#if defined(ARDUINO_TEENSY41) && defined(ENABLE_APP_FREAKOUT_FX)
#define JF_FX 1                 // the Freakout FX audio page
#include "../fx/FX_Page.h"
#endif

// App version, shown on the GLOBAL page. Bump it with every change you flash.
// (Separate from kVersion below, which is the save-data format.)
#define JF_APP_VERSION "8.3"

// FLASHMEM: screen, menu and save code runs from flash, keeping the fast RAM (RAM1)
// for the 60 us tick. Never on Controller() or anything the engine calls each tick.
static_assert(OC_CORE_TIMER_RATE == jf::kTickMicros, "JF_Engine assumes a 60 us tick");

// The engine (about 3.2 KB) lives in RAM2 on the Teensy (v8.3): DMAMEM, the OCRAM behind the cache,
// so RAM1 keeps its room (the audio image is short of it). There is one app, so one engine. DMAMEM
// is not cleared at power on, so it is built with value-initialising placement new. The PC tests
// keep it a plain member (they make many apps); JF_ENGINE_RAM2_TEST tries this path on the PC.
#if defined(__IMXRT1062__) || defined(JF_ENGINE_RAM2_TEST)
#define JF_ENGINE_RAM2 1
#include <new>
#ifndef DMAMEM
#define DMAMEM
#endif
// At file scope, not inside an inline function: a static there would sit in a COMDAT section,
// which the compiler refuses to share .dmabuffers with the firmware's own DMAMEM data.
alignas(jf::Engine) static DMAMEM uint8_t jf_engine_mem[sizeof(jf::Engine)];
inline void *JF_EngineRam2() { return jf_engine_mem; }
#endif
#if defined(__IMXRT1062__) && defined(ARDUINO_TEENSY41)
#define JF_MIDI 1                 // MIDI clock out on the TRS jack (Serial8) and USB
#include "OC_gpio.h"
#endif

// bytes saved: version + bpm(2) + sync + MIDI OUT (format 10; ppqn before) + 8 lanes * 45 + 8 CV slots * 4, then (format 9)
// 8 CV sources + the G1 / G2 lanes (2) + the SCOPE now mark (1), then (format 10) swing (1), 8 lanes *
// 4 feel settings, 4 macros * 8 lanes * 4 (amount and the 3 settings it started from), and 8 locked
// patterns * 48 = 953
static constexpr size_t JF_LANE_BYTES = 45;
static constexpr size_t JF_SLOT_BYTES = 4;
static constexpr size_t JF_V9_BYTES = jf::kLanes + 3;
static constexpr size_t JF_PAT_BYTES = 1 + 3 * 4 + 1 + 2 + 32;   // locked?, gate / accent / tie, length, seed, drift
static constexpr size_t JF_V10_BYTES = 1 + jf::kLanes * 4 + jf::MC_COUNT * jf::kLanes * 4 + jf::kLanes * JF_PAT_BYTES;
static constexpr size_t JF_STORAGE_SIZE = 5 + jf::kLanes * JF_LANE_BYTES + jf::kLanes * JF_SLOT_BYTES + JF_V9_BYTES + JF_V10_BYTES;
static_assert(JF_STORAGE_SIZE == 953, "the save layout above");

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
    P_RANGE, P_TRANS, P_OCT, P_SLEW, P_SCALE, P_ROOT, P_DRIFT, P_LOCK, P_BANK, P_COPY, P_OCTJ, P_REPEAT, P_BIAS, P_MUTE, P_XDROP, P_SKEW, P_ATT, P_DEC,
    P_NUDGE, P_HUMAN, P_RESTART, P_RISER,         // v8.3
    P_COUNT
  };
  // GLOBAL (v8.3): two columns. Left BPM, SWING, SYNC (INT, EXT, MIDI), KIT (turn picks, press asks
  // LOAD <kit>?, press again loads); right RESET, BANK, MIDI (out: OFF, TRS, USB, BOTH), SAVE (with
  // the version). The cursor goes in this order.
  enum GlobalParam : int8_t { G_BPM, G_SWING, G_SYNC, G_KIT, G_RESET, G_BANK, G_MIDI, G_SAVE, G_COUNT };
  enum SyncMode : int8_t { SYNC_INT, SYNC_EXT, SYNC_MIDI, SYNC_COUNT };
  enum MidiOut : uint8_t { MO_OFF, MO_TRS, MO_USB, MO_BOTH, MO_COUNT };
  static constexpr uint8_t kExtPpqn = 4, kMidiPpqn = 24;   // trigger clock: 16ths; MIDI clock: 24 a beat

  enum Page : int8_t { PAGE_LANE, PAGE_PLAY, PAGE_CV, PAGE_GLOBAL,
#ifdef JF_FX
    PAGE_FX,
#endif
    PAGE_COUNT };
  enum LanePage : int8_t { LP_SOUND, LP_PATTERN, LP_MOD, LP_SCOPE, LP_COUNT };   // SCOPE: CV lanes only
  enum ModField : int8_t { MF_PARAM, MF_ATTEN, MF_OFFSET, MF_COUNT };
  enum CvParam : int8_t { C_SOURCE, C_TARGET, C_PARAM, C_ATTEN, C_OFFSET, C_COUNT };   // v8.2: SR first
  enum Recipe : int8_t { R_BREATHE, R_OPENUP, R_GENERATE, R_CHAOS, R_DUCK, R_SONG, R_COUNT };

  static constexpr uint8_t kVersion = 10;     // 2 to 9 still load

  FLASHMEM void Start() {
    engine.pitch_fn = &JF_PitchFn;
    engine.default_scale = OC::Scales::SCALE_SEMI;          // chromatic
    engine.acid_scale = OC::Scales::SCALE_SEMI + 6;         // natural minor (AEOL)
    engine.Init();
    engine.running = false;                               // wait for a press of Z (the bolt)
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
    const bool ext = SyncMode() == SYNC_EXT;
    if (Clock(0) && ext) engine.ExtPulse();
    MidiIn();
    // raw CV in pitch units (1536 per volt), straight from the ADC. The firmware's own input
    // map is bypassed on purpose: this app does its own attenuverter and offset.
    for (int ch = 0; ch < jf::kLanes; ++ch) engine.cv_in[ch] = HS::frame.In(ch);
    engine.Tick();
    for (int ch = 0; ch < jf::kLanes; ++ch) Out(ch, engine.out[ch]);
    MidiOutTick();
  }

  int SyncMode() const { return !engine.ext_sync ? SYNC_INT : (engine.ext_ppqn >= kMidiPpqn ? SYNC_MIDI : SYNC_EXT); }
  FLASHMEM void SetSyncMode(int m) {
    engine.ext_sync = m != SYNC_INT;
    engine.ext_ppqn = m == SYNC_MIDI ? kMidiPpqn : kExtPpqn;
    engine.StopExt();
  }

  // MIDI in (SYNC MIDI): the firmware's main loop reads every MIDI port into HS::frame.MIDIState.
  // Start (or Continue) runs from step 1, Stop stops as Z does, and each clock is a pulse of the
  // external clock at 24 a beat. In the other modes the flags are cleared so nothing old waits.
  void MidiIn() {
    auto &m = HS::frame.MIDIState;
    if (SyncMode() != SYNC_MIDI) { m.start_q = 0; m.stop_q = 0; midi_seen_ = m.clock_count; return; }
    if (m.start_q) {
      m.start_q = 0; midi_seen_ = 0;
      engine.running = true;
      engine.ResetPosition();
    }
    if (m.stop_q) {
      m.stop_q = 0;
      if (engine.running) { engine.running = false; engine.reset_req = 1; engine.StopExt(); }
    }
    const uint8_t c = m.clock_count;                    // 0..23, counts the clocks the loop has read
    int d = ((int)c - (int)midi_seen_ + 24) % 24;
    midi_seen_ = c;
    while (d-- > 0) engine.ExtPulse();
  }

  // MIDI out: after the tick, from the master position. Start when the engine starts running or
  // a reset lands while it runs (the first clock then marks step 1), Stop when it stops, and one
  // clock each time the position crosses a 24th of a beat. Turned on mid-song it joins with clocks.
  void MidiOutTick() {
    const bool run = engine.running;
    const bool start = run && (!midi_run_ || engine.resets != midi_resets_);
    const bool stop = !run && midi_run_;
    midi_run_ = run; midi_resets_ = engine.resets;
    if (!midi_out_) return;
    if (start) { MidiSend(0xFA); midi_k_ = -1; }
    if (stop) MidiSend(0xFC);
    if (!run) return;
    const int32_t k = engine.MidiClock();
    if (k == midi_k_) return;
    int n = k - midi_k_;
    if (n < 0 || n > 3) n = 1;                           // a wrap or a jump: one clock, no burst
    midi_k_ = k;
    while (n-- > 0) MidiSend(0xF8);
  }
  void MidiSend(uint8_t b) {
#if defined(JF_MIDI)
    if (midi_out_ & MO_USB) usbMIDI.sendRealTime(b);
    if ((midi_out_ & MO_TRS) && MIDI_Uses_Serial8) MIDI1.sendRealTime(midi::MidiType(b));
#elif defined(ARDUINO)
    (void)b;                                             // another board: no MIDI out
#else
    if (midi_log_n_ < sizeof(midi_log_)) midi_log_[midi_log_n_++] = b;   // the PC tests read these
    ++midi_sent_[b == 0xF8 ? 0 : (b == 0xFA ? 1 : 2)];
#endif
  }

  FLASHMEM void View() const {
    // Header (v8.0): the app name, then one square per page in the page order (PLAY, SOUND,
    // PATTERN, SCOPE, MOD, CV, GLOBAL, and FX in the FX build); the filled one is this page. SCOPE
    // has a square only on a CV lane, and its page uses the whole screen (no header). On the FX page
    // the name is the FX page's title (FX, DRY, THROW, ...).
    if (page == PAGE_LANE && ShownPage() == LP_SCOPE) { DrawScopePage(); return; }
#ifdef JF_FX
    gfxHeader(page == PAGE_FX ? fx_.Title() : "Jan's FO");
#else
    gfxHeader("Jan's FO");
#endif
    for (int st = 0, k = 0; st < ST_COUNT; ++st) {
      if (st == ST_SCOPE && !HasScope(lane_sel)) continue;
#ifdef JF_FX
      const int x = kPageDotX + k * 4;                    // one more page: 3 px squares, x 52..82 (BPM at 88)
      if (st == Stop()) gfxRect(x, 3, 3, 4); else gfxFrame(x, 3, 3, 4);
#else
      const int x = kPageDotX + k * 5;                    // 4 px squares, 1 px apart: x 52..85 (BPM at 88)
      if (st == Stop()) gfxRect(x, 3, 4, 4); else gfxFrame(x, 3, 4, 4);
#endif
      ++k;
    }
    if (SyncMode() == SYNC_MIDI) {
      gfxPrint(94, 1, "MIDI");                            // MIDI clock in, clear of the run mark
    } else if (SyncMode() == SYNC_EXT) {
      gfxPrint(100, 1, "x4");                             // trigger clock, 4 pulses a beat
    } else {
      gfxPos(88, 1);
      gfxPrint(engine.bpm10 / 10);
      gfxPrint(".");
      gfxPrint(engine.bpm10 % 10);
    }
    // run / stop. The firmware font has no '|', so stop is drawn as two bars.
    if (engine.running) gfxPrint(122, 1, ">");
    else { gfxRect(122, 2, 2, 6); gfxRect(125, 2, 2, 6); }

#ifdef JF_FX
    if (page == PAGE_FX) { fx_.Draw(); return; }
#endif
    if (page == PAGE_CV) { DrawCvStrip(); DrawCvParams(); return; }
    DrawLaneStrip();
    if (page == PAGE_PLAY) { DrawPlay(); return; }
    if (page == PAGE_GLOBAL) DrawGlobal(); else DrawLaneParams();
  }

  // ---- UI --------------------------------------------------------------
  FLASHMEM void OnEncoderL(int dir) {
#ifdef JF_FX
    if (page == PAGE_FX) { fx_.TurnLeft(dir); return; }
#endif
    if (SeedEntry()) {                                    // typing a seed: pick the digit
      seed_digit = (int8_t)constrain(seed_digit + (dir > 0 ? 1 : -1), 0, 4);
      ResetCursor();
      return;
    }
    if (page == PAGE_PLAY) {                              // v8.0: the left knob always picks the setting
      play_set = (int8_t)((play_set + (dir > 0 ? 1 : PS_COUNT - 1)) % PS_COUNT);
      play_snap_ok = false;
      return;
    }
    if (page == PAGE_CV) {
      cv_sel = constrain(cv_sel + (dir > 0 ? 1 : -1), 0, jf::kLanes - 1);
    } else if (page == PAGE_GLOBAL) {
      gcursor = constrain(gcursor + (dir > 0 ? 1 : -1), 0, G_COUNT - 1);
      g_ask = -1;                                         // turning away cancels LOAD? / SAVE?
    } else if (lane_page == LP_MOD) {
      lane_sel = constrain(lane_sel + (dir > 0 ? 1 : -1), 0, jf::kLanes - 1);
    } else if (lane_page == LP_SCOPE) {                   // SCOPE: the next CV lane that way
      for (int l = lane_sel + (dir > 0 ? 1 : -1); l >= 0 && l < jf::kLanes; l += dir > 0 ? 1 : -1)
        if (HasScope(l)) { lane_sel = (int8_t)l; break; }
      if (scope_vs == lane_sel + 1) scope_vs = 0;
      if (scope_cursor < ScopeFirst()) scope_cursor = (int8_t)ScopeFirst();   // a follower has no ratio
    } else {
      const int keep = CurrentParam();
      lane_sel = constrain(lane_sel + (dir > 0 ? 1 : -1), 0, jf::kLanes - 1);
      RefindCursor(keep);
    }
    isEditing = false;
  }

  FLASHMEM void OnEncoderR(int dir) {
#ifdef JF_FX
    if (page == PAGE_FX) { fx_.TurnRight(dir); return; }
#endif
    if (SeedEntry()) { SeedDigit(dir > 0 ? 1 : -1); return; }   // typing a seed: change the digit
    if (page == PAGE_PLAY) {                              // v8.0: adjusting = change it; else pick the lane
#ifdef JF_FX
      if (play_set == PS_MORPH) { fx_.MorphTurn(dir > 0 ? 1 : -1); return; }   // live at once, no lane to pick
#endif
      if (play_adj) PlayTurn(dir);
      else PlayPick(dir);
      return;
    }
    if (page == PAGE_CV && rec_open) {                    // recipe list: pick a recipe
      rec_cursor = (int8_t)constrain(rec_cursor + (dir > 0 ? 1 : -1), 0, R_COUNT - 1);
      return;
    }
    g_ask = -1;                                           // any turn cancels LOAD? / SAVE?
    if (page == PAGE_GLOBAL && gcursor == G_KIT) {        // v8.3: the KIT row picks at once, a press loads
      kit_sel = (int8_t)constrain(kit_sel + (dir > 0 ? 1 : -1), 0, jf::Engine::kNumKits - 1);
      return;
    }
    if (EditMode()) {
      if (page == PAGE_CV) EditCv(cv_cursor, dir);
      else if (page == PAGE_GLOBAL) EditGlobal(gcursor, dir);
      else if (lane_page == LP_MOD) EditLaneMod(mod_cursor / MF_COUNT, mod_cursor % MF_COUNT, dir);
      else if (lane_page == LP_SCOPE) EditScope(scope_cursor < ScopeFirst() ? ScopeFirst() : scope_cursor, dir);
      else EditLane(CurrentParam(), dir);
    } else if (page == PAGE_CV) {
      cv_cursor = constrain(cv_cursor + (dir > 0 ? 1 : -1), 0, C_COUNT - 1);
    } else if (page == PAGE_LANE && lane_page == LP_MOD) {
      mod_cursor = constrain(mod_cursor + (dir > 0 ? 1 : -1), 0, jf::kLanes * MF_COUNT - 1);
    } else if (page == PAGE_LANE && lane_page == LP_SCOPE) {
      scope_cursor = (int8_t)constrain(scope_cursor + (dir > 0 ? 1 : -1), ScopeFirst(), SF_COUNT - 1);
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
#ifdef JF_FX
    if (page == PAGE_FX) { fx_.PressRight(); return; }
#endif
    if (SeedEntry()) {                                    // typing a seed: set it (lands on the bar's 1)
      engine.SetSeed(lane_sel, seed_num);
      seed_digit = -1; isEditing = false;
      return;
    }
#ifdef JF_FX
    if (page == PAGE_PLAY && play_set == PS_MORPH) { fx_.MorphRandom(micros()); return; }
#endif
    if (page == PAGE_PLAY) { play_adj = !play_adj; return; }   // v8.0: select the lane / group to adjust, or back
    if (page == PAGE_CV) {
      if (rec_open) LoadRecipe(rec_cursor);               // load it into the selected input
      else CursorToggle();
      return;
    }
    if (page == PAGE_LANE && lane_page == LP_SCOPE && scope_cursor == SF_MARK) {   // NOW LINE / TICK: one press
      scope_tick = !scope_tick; isEditing = false; return;
    }
    if (page == PAGE_LANE && (lane_page == LP_MOD || lane_page == LP_SCOPE)) { CursorToggle(); return; }
    if (page == PAGE_GLOBAL) {
      if (gcursor == G_KIT || gcursor == G_SAVE) {        // v8.3: the first press asks (LOAD <kit>? / SAVE?)
        if (g_ask != gcursor) { g_ask = gcursor; return; }
        g_ask = -1;
        if (gcursor == G_KIT) {
          engine.LoadKit(kit_sel);
          ApplyScales();
          engine.ResetPosition();
          RefindCursor(P_TYPE);
        } else {
          SaveNow();
        }
        g_done = gcursor; g_done_at = engine.ticks;       // LOADED / SAVED for about a second
        return;
      }
      if (gcursor == G_RESET) { engine.reset_req = 2; return; }
      CursorToggle();
      return;
    }
    if (CurrentParam() == P_MUTE) {
      engine.lane[lane_sel].mute ^= 1;
      return;
    }
    if (CurrentParam() == P_XDROP) {                      // one press, no edit mode
      engine.lane[lane_sel].xdrop ^= 1;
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

  // Left press: on PLAY it randomises the setting on the selection (v8.0). Elsewhere it does
  // nothing (A and B step the pages). Hold: mute or unmute the lane.
  FLASHMEM void OnPressL() {
#ifdef JF_FX
    if (page == PAGE_FX) { fx_.PressLeft(); return; }
    if (page == PAGE_PLAY && play_set == PS_MORPH) { fx_.MorphLock(); return; }
#endif
    if (page == PAGE_PLAY) PlayRandom();
  }
  // ---- pages (v8.0): one list, B = next, A = previous, wrapping at both ends ---------------------
  // PLAY, SOUND, PATTERN, SCOPE (CV lanes only), MOD, CV, GLOBAL (the user's order), then FX in the
  // FX build (so A from PLAY opens it).
  enum PageStop : int8_t { ST_PLAY, ST_SOUND, ST_PATTERN, ST_SCOPE, ST_MOD, ST_CV, ST_GLOBAL,
#ifdef JF_FX
    ST_FX,
#endif
    ST_COUNT };
  FLASHMEM int Stop() const {
#ifdef JF_FX
    if (page == PAGE_FX) return ST_FX;
#endif
    if (page == PAGE_PLAY) return ST_PLAY;
    if (page == PAGE_CV) return ST_CV;
    if (page == PAGE_GLOBAL) return ST_GLOBAL;
    switch (ShownPage()) {
      case LP_PATTERN: return ST_PATTERN;
      case LP_SCOPE:   return ST_SCOPE;
      case LP_MOD:     return ST_MOD;
      default:         return ST_SOUND;
    }
  }
  FLASHMEM void GoStop(int st) {
    if (page == PAGE_LANE) lp_cursor[lane_page] = cursor;   // each lane page keeps its own cursor
    if (page == PAGE_PLAY && st != ST_PLAY) { play_snap_ok = false; play_adj = false; }   // leaving PLAY
    seed_digit = -1;                                      // cancels typing a seed
    isEditing = false;
    rec_open = false;                                     // and closes the recipe list
    g_ask = -1;                                           // and LOAD? / SAVE?
#ifdef JF_FX
    if (st == ST_FX) { page = PAGE_FX; return; }
    if (page == PAGE_FX) fx_.Leave();
#endif
    switch (st) {
      case ST_PLAY:   page = PAGE_PLAY; return;
      case ST_CV:     page = PAGE_CV; return;
      case ST_GLOBAL: page = PAGE_GLOBAL; return;
      case ST_PATTERN: lane_page = LP_PATTERN; break;
      case ST_SCOPE:   lane_page = LP_SCOPE; break;
      case ST_MOD:     lane_page = LP_MOD; break;
      default:         lane_page = LP_SOUND; break;
    }
    page = PAGE_LANE;
    cursor = lp_cursor[lane_page];
    if (lane_page == LP_SOUND || lane_page == LP_PATTERN) {
      int8_t list[P_COUNT];
      const int n = BuildList(lane_sel, list);
      cursor = (int8_t)constrain((int)cursor, 0, n - 1);
    }
  }
  FLASHMEM void StepPage(int dir) {                     // SCOPE is skipped on a lane without one
    int st = Stop();
    do { st = (st + (dir > 0 ? 1 : ST_COUNT - 1)) % ST_COUNT; } while (st == ST_SCOPE && !HasScope(lane_sel));
    GoStop(st);
  }

  // Hold right: on PLAY (right knob on one lane) cycle its group; on the CV page open or close the
  // recipe list; on the PATTERN page's Seed row type a seed.
  FLASHMEM void OnHoldR() {
#ifdef JF_FX
    if (page == PAGE_PLAY && play_set == PS_MORPH) { fx_.MorphPlain(); return; }
#endif
    if (page == PAGE_PLAY) {                              // v7.9: put the lane in G1, G2 or neither
      if (!PlayMulti()) {
        const uint8_t bit = (uint8_t)(1u << lane_sel);
        const int g = LaneGroup(lane_sel);
        play_grp_mask[0] &= (uint8_t)~bit; play_grp_mask[1] &= (uint8_t)~bit;
        if (g < 2) play_grp_mask[g] |= bit;               // none -> G1 -> G2 -> none
      }
      return;
    }
    if (page == PAGE_CV) { rec_open = !rec_open; isEditing = false; return; }   // v8.2 recipes
    if (SeedEntry()) return;                              // already typing: keep the digits
    if (page != PAGE_LANE || ShownPage() != LP_PATTERN || CurrentParam() != P_SEED) return;
    if (engine.lane[engine.LeaderOf(lane_sel)].lock) return;            // a locked lane keeps its seed
    seed_num = engine.TargetSeed(lane_sel);
    seed_digit = 0; isEditing = false;
    ResetCursor();
  }
  FLASHMEM bool SeedEntry() const { return seed_digit >= 0; }
  FLASHMEM void SeedDigit(int step) {                   // one digit up or down, 0-9 wrapping, top 65535
    uint32_t p = 1;                                       // the digit's place: 10000 for digit 0 .. 1 for digit 4
    for (int k = seed_digit; k < 4; ++k) p *= 10;
    const int d = (int)((seed_num / p) % 10);
    uint32_t n = seed_num - (uint32_t)d * p + (uint32_t)((d + step + 10) % 10) * p;
    if (n > 65535u) n = 65535u;
    seed_num = (uint16_t)n;
    ResetCursor();
  }

  FLASHMEM void OnHoldL() {
#ifdef JF_FX
    if (page == PAGE_FX) { fx_.HoldLeft(); return; }
    if (page == PAGE_PLAY && play_set == PS_MORPH) { fx_.MorphSwitch(); return; }
#endif
    if (page == PAGE_LANE || (page == PAGE_PLAY && !PlayMulti())) engine.lane[lane_sel].mute ^= 1;
  }


  // Run / stop: Z (the lightning bolt, as in Quadrants). Stop rewinds every lane to
  // step 1 and keeps drift; with an external clock the next pulse after a start is step 1.
  FLASHMEM void ToggleRun() {
    engine.running = !engine.running;
    if (!engine.running) { engine.reset_req = 1; engine.StopExt(); }
  }

  // A (UP, top left): the previous page. B (DOWN): the next page (v8.0, one page list).
  FLASHMEM void OnPressA() { StepPage(-1); }
  FLASHMEM void OnPressDown() { StepPage(+1); }
  // Y: a short press cancels typing a seed; on PLAY (v8.0) it drops the setting to 0 on the selection,
  // and a second press brings it back (PlayZero; on Morph FX the set showing); on the CV page (v8.2)
  // it undoes the last recipe and closes the list. Hold Y on PLAY = FREAKOUT, or on Morph FX all
  // three FX sets clean (OnHoldY).
  FLASHMEM void OnPressY() {
    if (SeedEntry()) { seed_digit = -1; return; }
    if (page == PAGE_PLAY) PlayZero();
    if (page == PAGE_CV) { rec_open = false; UndoRecipe(); }
  }
  FLASHMEM void OnHoldY() {
    if (page != PAGE_PLAY) return;                        // v7.8: PLAY only
#ifdef JF_FX
    if (play_set == PS_MORPH) { fx_.MorphClear(true); return; }   // v8.3: no FREAKOUT on Morph FX
#endif
    engine.Freakout();                                    // new seeds on the next bar
  }
  // SAVE on GLOBAL (v8.3): what the app menu's long press does, from here. The app's tick waits while
  // it writes (as in the menu), so the outputs hold for a moment.
  FLASHMEM void SaveNow() {
    OC::CORE::app_isr_enabled = false;
    delay(1);
    OC::save_app_data();
    OC::CORE::app_isr_enabled = true;
  }

  // ---- recipes (v8.2): ready-made lane patches, loaded into the selected CV input --------------
  // Hold right on the CV page opens the list, right turn picks, right press loads (SR, TG, PM, AT,
  // OS of the input), short Y undoes the last one. The attenuverter is worked out from the source
  // lane's level, so its whole swing covers the range whatever its level. DUCK and SONG also make
  // lane 8 the source they need; Y puts lane 8 back too.
  //   BREATHE   L5 (sine) -> Energy on ALL, 0..100 %
  //   OPEN UP   L6 (triangle) -> Focus on the first pitch lane, 0..100 % (none: shows --, loads nothing)
  //   GENERATE  L8 (random) -> Seed of lane 1: a new pattern on every value
  //   CHAOS     L7 (smooth random) -> its own Skew, -100..+100
  //   DUCK      lane 8 = a 0..5 V envelope on lane 1's hits -> Level of lane 5, -50 % (about 100 down at the peak)
  //   SONG      lane 8 = a 16-bar ramp -> Bank on ALL: A, B, C, D, four bars each (from bank A);
  //             Y keeps the bank playing
  FLASHMEM static const char *RecipeName(int r) {
    static const char *const n[R_COUNT] JF_FLASH(recipe_names) = { "BREATHE", "OPEN UP", "GENERATE", "CHAOS", "DUCK", "SONG" };
    return r >= 0 && r < R_COUNT ? n[r] : "?";
  }
  FLASHMEM int FirstPitchLane() const {
    for (int l = 0; l < jf::kLanes; ++l)
      if (engine.lane[l].type == jf::TYPE_CV && engine.lane[l].shape == jf::SHAPE_PITCH) return l;
    return -1;
  }
  // The attenuverter (units of 5 %) that makes a lane at level lv (+-lv/10 V) cover span % of a range:
  // 5 V at 100 % is the whole range, so a full +-10 V lane needs 25 %.
  FLASHMEM static int8_t FitAtten(int lv, int span) {
    const int a = abs(lv);
    return (int8_t)constrain(a ? (5 * span + a / 2) / a : 40, 1, 40);
  }
  // Recipe r for input `in`: the slot, and which lane it rebuilds (-1 none). False = nothing to load.
  FLASHMEM bool RecipeSlot(int r, int in, jf::ModSlot &m, int &rebuild) const {
    rebuild = -1;
    auto from = [&](int l) { m.src = jf::SourceCode(jf::kLanes + l, in); };
    switch (r) {
      case R_BREATHE:  from(4); m.target = jf::kModTargetAll; m.param = jf::JM_ENERGY;
                       m.atten = FitAtten(engine.lane[4].level, 100); m.offset = 10; break;
      case R_OPENUP: {
        const int p = FirstPitchLane();
        if (p < 0) return false;
        from(5); m.target = (uint8_t)(p + 1); m.param = jf::JM_FOCUS;
        m.atten = FitAtten(engine.lane[5].level, 100); m.offset = 10;
      } break;
      case R_GENERATE: from(7); m.target = 1; m.param = jf::JM_SEED;
                       m.atten = FitAtten(engine.lane[7].level, 100); m.offset = 0; break;
      case R_CHAOS:    from(6); m.target = 7; m.param = jf::JM_SKEW;
                       m.atten = FitAtten(engine.lane[6].level, 100); m.offset = 0; break;
      case R_DUCK:     from(7); m.target = 5; m.param = jf::JM_LEVEL; m.atten = -10; m.offset = 0; rebuild = 7; break;
      case R_SONG:     from(7); m.target = jf::kModTargetAll; m.param = jf::JM_BANK; m.atten = 27; m.offset = -2; rebuild = 7; break;
      default: return false;
    }
    return true;
  }
  // DUCK and SONG: make lane l (8) the source.
  FLASHMEM void RecipeLane(int r, int l) {
    engine.SetType(l, jf::TYPE_CV);
    jf::LaneSettings &L = engine.lane[l];
    L.level = 50; L.offset = 0; L.skew = 0; L.att = 50; L.dec = 50;
    L.src = jf::SRC_EUCLID; engine.ApplyPreset(l, jf::kEuclidOff); L.prob = 100; L.lock = 0;   // every step plays
    if (r == R_DUCK) {                                    // 0..5 V, falls over each of lane 1's steps that sound
      L.shape = jf::SHAPE_EXP_ENV; L.width = 100; L.follow = 1;
    } else {
      // 0 V rising to +5 V over 16 bars, then a drop back to 0 V in the last 1 % (a trapezoid with
      // width 1, attack 100, decay 1 is a one-sided saw). It starts and rests at 0 V, so a stopped
      // lane 8 (its offset, 0 V) reads as bank A. AT 135 % OS -10 %: the bank passes 1, 2 and 3
      // halfway through bars 4, 8 and 12, so B, C and D land on the 1 of bars 5, 9 and 13, and A
      // comes back on the wrap.
      L.shape = jf::SHAPE_TRAPEZOID; L.width = 1; L.att = 100; L.dec = 1; L.follow = 0; L.phase = 0;
      L.ratio = (uint8_t)jf::FindRatio(1, 64);
    }
    engine.st[l].resync = true;
  }
  FLASHMEM void LoadRecipe(int r) {
    jf::ModSlot m; int rebuild = -1;
    if (!RecipeSlot(r, cv_sel, m, rebuild)) return;       // OPEN UP with no pitch lane
    rec_in = cv_sel; rec_slot = engine.mod[cv_sel]; rec_lane = (int8_t)rebuild;
    if (rebuild >= 0) { rec_keep = engine.lane[rebuild]; RecipeLane(r, rebuild); }
    engine.mod[cv_sel] = m;
    rec_open = false;
  }
  // Y puts the input (and the lane it rebuilt) back. v8.3: every lane's Bank is set to the bank it
  // plays now, so a SONG that moved the banks leaves the music where it is.
  FLASHMEM void UndoRecipe() {
    if (rec_in < 0) return;
    engine.mod[rec_in] = rec_slot;
    if (rec_lane >= 0) {
      engine.lane[rec_lane] = rec_keep;
      engine.st[rec_lane].resync = true;
      if (rec_keep.shape == jf::SHAPE_PITCH) ApplyScale(rec_lane);
    }
    for (int l = 0; l < jf::kLanes; ++l)
      if (engine.LeaderOf(l) == l && (engine.lane[l].bank & 3) != engine.PlayingBank(l)) engine.SelectBank(l, engine.PlayingBank(l));
    rec_in = -1; rec_lane = -1;
  }
  FLASHMEM void OnPressX() {                        // X: drop the X lanes / bring them back on the bar
#ifdef JF_FX
    if (page == PAGE_FX) return;                    // there, X held is the break repeat
#endif
    engine.XPress();
  }

  // ---- which settings does this lane show? --------------------------------------
  // This is the point of lane types: a trigger lane never shows scales, a pitch
  // lane never shows trigger length, and a lane that follows another does not show
  // timing or pattern settings it does not use.
  // Each lane has three list pages in the page list (a CV lane adds SCOPE, drawn by DrawScopePage,
  // not here):
  //   SOUND    (v7.8) ratio, type, then the type's settings: TRIG trig length, level; GATE width,
  //            level; CV shape, level, offset, width, attack, decay, skew, restart, riser (v8.3);
  //            PITCH shape, scale, root, range, octave, offset, bias, slide, repeat, octave jump,
  //            transpose; then X drop, mute. A follower has no ratio or restart (its leader's timing).
  //   PATTERN  (v7.8) source, seed, Euclid / steps / pulses / rotate or density / steps / rotate,
  //            loop, accent, tie, phase, nudge and humanize (v8.3, not on CV shapes), drift (3PO),
  //            probability, copy seed, bank, lock, follow
  //   MOD      the 8 CV inputs as seen from this lane (built in DrawLaneMods, not here)
  // A follower's PATTERN page shows only FL: its timing and pattern come from the leader.
  FLASHMEM int BuildList(int l, int8_t *o, int lp) const {
    const jf::LaneSettings &s = engine.lane[l];
    const bool fol = engine.LeaderOf(l) != l;
    const bool pitch = s.type == jf::TYPE_CV && s.shape == jf::SHAPE_PITCH;
    int n = 0;
    if (lp == LP_SOUND) {                               // v7.8: Ratio first (a follower has none)
      if (!fol) o[n++] = P_RATIO;
      o[n++] = P_TYPE;
      if (pitch) {
        o[n++] = P_SHAPE; o[n++] = P_SCALE; o[n++] = P_ROOT; o[n++] = P_RANGE; o[n++] = P_OCT;
        o[n++] = P_OFFSET; o[n++] = P_BIAS; o[n++] = P_SLEW; o[n++] = P_REPEAT; o[n++] = P_OCTJ;
        o[n++] = P_TRANS;
      } else if (s.type == jf::TYPE_CV) {
        o[n++] = P_SHAPE; o[n++] = P_LEVEL; o[n++] = P_OFFSET; o[n++] = P_WIDTH;
        o[n++] = P_ATT; o[n++] = P_DEC; o[n++] = P_SKEW;
        if (!fol) o[n++] = P_RESTART;                     // v8.3 (a follower runs on its leader's time)
        o[n++] = P_RISER;
      } else {                                            // TRIG: Trig length; GATE: Width
        o[n++] = P_WIDTH; o[n++] = P_LEVEL;
      }
      o[n++] = P_XDROP;
      o[n++] = P_MUTE;
    } else if (lp == LP_PATTERN) {                      // v7.8 order
      if (!fol) {
        o[n++] = P_SRC;
        o[n++] = P_SEED;
        if (s.src == jf::SRC_EUCLID) { o[n++] = P_EUCLID; o[n++] = P_STEPS; o[n++] = P_PULSES; o[n++] = P_ROT; }
        else { o[n++] = P_DENS; o[n++] = P_STEPS; o[n++] = P_ROT; }
        o[n++] = P_LOOP;
        if (s.type != jf::TYPE_CV) o[n++] = P_ACC;
        if (s.type != jf::TYPE_CV || pitch) o[n++] = P_TIE;
        o[n++] = P_PHASE;
        if (jf::Engine::Feel(s)) { o[n++] = P_NUDGE; o[n++] = P_HUMAN; }   // v8.3: step lanes
        if (s.src == jf::SRC_3PO) o[n++] = P_DRIFT;
        o[n++] = P_PROB; o[n++] = P_COPY; o[n++] = P_BANK; o[n++] = P_LOCK;
      }
      o[n++] = P_FOLLOW;
    }
    return n;
  }
  FLASHMEM int BuildList(int l, int8_t *o) const { return BuildList(l, o, lane_page); }
  // Both setting pages together (used by the tests).
  FLASHMEM int BuildAll(int l, int8_t *o) const {
    const int n = BuildList(l, o, LP_SOUND);
    return n + BuildList(l, o + n, LP_PATTERN);
  }


private:
#ifdef JF_ENGINE_RAM2
  jf::Engine &engine = *::new (JF_EngineRam2()) jf::Engine();
#else
  jf::Engine engine;
#endif
#ifdef JF_FX
  fx::Page fx_;
  uint32_t fx_beat_ = 0;          // the beat Loop() last saw (CV on the FX sets)
#endif
  int8_t lane_sel = 0;
  int8_t cursor = 0;              // index into the lane's visible settings
  int8_t gcursor = 0;
  int8_t g_ask = -1;              // GLOBAL (v8.3): G_KIT or G_SAVE after its first press, -1 = none
  int8_t g_done = -1;             // the one done last (LOADED / SAVED), shown until g_done_at + 1 s
  uint32_t g_done_at = 0;         // engine.ticks when it was done
  int8_t kit_sel = 0;
  uint8_t midi_out_ = MO_OFF;     // MIDI OUT (v8.3, saved): bit 0 TRS, bit 1 USB
  bool midi_run_ = false;         // running as of the last tick (MIDI Start / Stop)
  uint8_t midi_resets_ = 0;       // engine.resets as of the last tick
  int32_t midi_k_ = -1;           // the last clock sent (engine.MidiClock())
  uint8_t midi_seen_ = 0;         // MIDI in: the clock count already turned into pulses
#if !defined(ARDUINO)
public:
  uint8_t midi_log_[64] = {};     // PC tests: the first bytes MIDI OUT would send
  size_t midi_log_n_ = 0;
  uint32_t midi_sent_[3] = {};    // and how many clocks, Starts, Stops
private:
#endif
  int8_t copy_to = 1;             // CP: which bank the current seed is copied to
  static constexpr const char *kBankNames[4] = { "A", "B", "C", "D" };
  int8_t page = PAGE_PLAY;        // v8.0: the app opens on PLAY, the first page
  int8_t play_set = 0;            // PLAY page: which setting (PlaySet)
  bool play_all = false;          // PLAY page: ALL lanes instead of lane_sel
  bool play_adj = false;          // PLAY page (v8.0): the right knob adjusts the value (true) or picks the lane
  uint32_t rnd_ = 0x9E3779B9u;    // PLAY randomise: the app's own random numbers (mixed with the clock and CV noise)
  int8_t play_grp = 0;            // PLAY page: 1 = G1, 2 = G2 instead of lane_sel (v7.9)
  uint8_t play_grp_mask[2] = {0, 0};   // the lanes in G1 and G2 (a lane is in one at most; saved, v8.2)
  int8_t macro_amt[jf::MC_COUNT][jf::kLanes] = {};        // macro amounts 0..100 per lane (Energy, Chaos, Space, Focus)
  uint8_t macro_base[jf::MC_COUNT][jf::kLanes][3] = {};   // the settings each macro started from
  // PLAY page, ALL: the shape. The first turn takes a snapshot of every lane's value; after that
  // a turn moves one group offset and each lane plays snapshot + offset, held in range.
  bool play_snap_ok = false;      // false = take a new snapshot on the next ALL turn
  int8_t play_snap_set = -1;      // which setting the snapshot is of
  uint8_t play_snap_mask = 0;     // which lanes it holds
  int8_t play_snap[jf::kLanes] = {0};          // values
  int16_t play_off = 0;           // the group offset
  // PLAY short Y (v8.0): what the drop to 0 replaced, so a second Y brings it back
  bool zero_ok = false;           // a drop can be undone
  int8_t zero_set = -1;           // the setting it was on
  uint8_t zero_mask = 0;          // the target lanes
  int8_t zero_val[jf::kLanes] = {0};   // their values before the drop
  int8_t lane_page = LP_SOUND;    // SOUND, PATTERN, MOD or SCOPE (A / B step the page list)
  int8_t seed_digit = -1;         // typing a seed (hold right on Seed): the digit 0-4, -1 = not typing
  uint16_t seed_num = 0;          // the number being typed
  int8_t lp_cursor[LP_COUNT] = {0, 0, 0, 0};
  int8_t mod_cursor = 0;          // MOD page: input * 3 + field
  int8_t scope_cursor = 0;        // SCOPE page: ratio, shape, dotted lane, level, offset, width, attack, decay, skew, now mark
  int8_t scope_vs = 0;            // SCOPE page: lane drawn dotted, 0 = none (not saved)
  bool scope_tick = false;        // SCOPE page (v8.0): mark "now" with a tick (true) or a dotted line (saved, v8.2)
  int8_t cv_sel = 0;              // which CV input the CV page edits
  int8_t cv_cursor = 0;
  bool rec_open = false;          // CV page (v8.2): the recipe list is open (not saved)
  int8_t rec_cursor = 0;          // the recipe picked in the list
  int8_t rec_in = -1;             // the input the last recipe went into, -1 = nothing to undo
  int8_t rec_lane = -1;           // the lane it rebuilt (DUCK, SONG), -1 = none
  jf::ModSlot rec_slot;           // that input before the recipe
  jf::LaneSettings rec_keep;      // that lane before the recipe
  // Z and A are also the firmware's shortcut keys (held with an encoder or a button). Each
  // acts on release only if it went down alone and nothing else was touched meanwhile.
  uint8_t mod_clean = 0;          // bit 0: Z pressed alone, bit 1: A pressed alone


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
    if (n == 0) return -1;
    return list[constrain((int)cursor, 0, n - 1)];
  }

  // After the list changes (new lane, new type), put the cursor back on the same
  // setting if the new list has it, otherwise on the first row.
  FLASHMEM void RefindCursor(int param) {
    int8_t list[P_COUNT];
    const int n = BuildList(lane_sel, list);
    int found = 0;
    if (n == 0) { cursor = 0; return; }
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
        l.shape = jf::kShapeOrder[constrain(jf::ShapeOrderIndex(l.shape) + dir, 0, jf::SHAPE_COUNT - 1)];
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
      case P_DENS:   l.density = (uint8_t)constrain(l.density + dir, 0, 7); break;
      case P_ACC:    l.accent  = (uint8_t)constrain(l.accent + dir, 0, 100); break;
      case P_TIE:    l.tie     = (uint8_t)constrain(l.tie + dir, 0, 100); break;
      case P_LOOP:   l.loop    = constrain(l.loop + dir, 0, 32); break;
      case P_SEED:   if (dir > 0) engine.RollSeed(lane_sel); else engine.UndoSeed(lane_sel); break;   // like PLAY (v7.7)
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
      case P_XDROP:  l.xdrop   = dir > 0 ? 1 : 0; break;
      case P_SKEW:   l.skew    = (int8_t)constrain(l.skew + dir, -100, 100); break;
      case P_ATT:    l.att     = (uint8_t)constrain(l.att + dir, 1, 100); break;
      case P_DEC:    l.dec     = (uint8_t)constrain(l.dec + dir, 1, 100); break;
      case P_NUDGE:  l.nudge   = (int8_t)constrain(l.nudge + dir, -jf::kNudgeMax, jf::kNudgeMax); break;
      case P_HUMAN:  l.human   = (uint8_t)constrain(l.human + dir, 0, jf::kHumanMax); break;
      case P_RESTART: l.restart = (uint8_t)constrain(l.restart + dir, 0, 100); break;
      case P_RISER:  l.riser   = (uint8_t)constrain(l.riser + step, 0, 3); break;
      default: break;
    }
  }

  // MOD page edit: input i, field f, from this lane's point of view.
  //   field 0: what the input moves on THIS lane. Turning goes OFF, then each setting; picking a
  //            setting claims the input for this lane (an input on ALL lanes stays on ALL).
  //   field 1, 2: attenuverter and offset, only while the input acts on this lane.
  FLASHMEM void EditLaneMod(int i, int f, int dir) {
    jf::ModSlot &m = engine.mod[i];
    const bool mine = m.target == lane_sel + 1 || m.target == jf::kModTargetAll;
    if (f == MF_PARAM) {
      int v = mine ? m.param + 1 : 0;
      v = constrain(v + (dir > 0 ? 1 : -1), 0, (int)jf::JM_COUNT);
      if (v == 0) { if (mine) m.target = 0; }
      else { m.param = (uint8_t)(v - 1); if (m.target != jf::kModTargetAll) m.target = (uint8_t)(lane_sel + 1); }
    } else if (mine && f == MF_ATTEN) {
      m.atten = (int8_t)constrain(m.atten + dir, -40, 40);
    } else if (mine && f == MF_OFFSET) {
      m.offset = (int8_t)constrain(m.offset + dir, -20, 20);
    }
  }

  FLASHMEM void EditCv(int p, int dir) {
    jf::ModSlot &m = engine.mod[cv_sel];
    const int step = dir > 0 ? 1 : -1;
    switch (p) {
      case C_SOURCE: m.src = jf::SourceCode(constrain(jf::SourceIndex(m, cv_sel) + step, 0, jf::kModSources - 1), cv_sel); break;
      case C_TARGET:
        m.target = (uint8_t)constrain(m.target + step, 0, kModTargetMax);
        if (m.target == jf::kModTargetFx && m.param >= jf::kFxSets) m.param = 0;   // MO first
        break;
      case C_PARAM:  m.param  = (uint8_t)constrain(m.param + step, 0, (m.target == jf::kModTargetFx ? jf::kFxSets : jf::JM_COUNT) - 1); break;
      case C_ATTEN:  m.atten  = (int8_t)constrain(m.atten + dir, -40, 40); break;     // 5 % per click
      case C_OFFSET: m.offset = (int8_t)constrain(m.offset + dir, -20, 20); break;
      default: break;
    }
  }

  FLASHMEM void EditGlobal(int p, int dir) {
    switch (p) {
      case G_BPM:  engine.SetBpm10(engine.bpm10 + dir * (abs(dir) > 1 ? 10 : 1)); break;
      case G_SWING: engine.swing = (uint8_t)constrain(engine.swing + dir, 50, 75); break;
      case G_SYNC: SetSyncMode(constrain(SyncMode() + (dir > 0 ? 1 : -1), 0, SYNC_COUNT - 1)); break;
      case G_MIDI: midi_out_ = (uint8_t)constrain((int)midi_out_ + (dir > 0 ? 1 : -1), 0, MO_COUNT - 1); break;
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
      if (l.mute) gfxPrint("-"); else if (engine.XOut(i)) gfxPrint("x"); else gfxPrint(i + 1);
      // type letter: T trigger, G gate, C cv, P pitch
      const char *tl = l.type == jf::TYPE_TRIG ? "T" : l.type == jf::TYPE_GATE ? "G" :
                       (l.shape == jf::SHAPE_PITCH ? "P" : "C");
      const int grp = page == PAGE_PLAY ? LaneGroup(i) : 0;    // v7.9: on PLAY a grouped lane shows its group
      if (grp) TinyDigit(x + 10, 12, grp);                // a small raised 1 or 2 where the type letter sits
      else gfxPrint(x + 9, 12, tl);
      // level meters only on GLOBAL; the lane pages use that space for the pattern and a 4th row
      if (page == PAGE_GLOBAL) {
        const int mid = x + 8;                            // bar from the centre, +-10 V = +-6 px
        int len = engine.out[i] * 6 / 15360;
        len = constrain(len, -6, 6);
        if (len >= 0) gfxRect(mid, 22, len + 1, 4); else gfxRect(mid + len, 22, -len, 4);
        gfxPixel(mid, 21);
      }
      // the selected lane is inverted; on PLAY whenever the right knob is on one lane (not ALL, G1, G2,
      // and not on Morph FX, which works on the whole mix)
      if (i == lane_sel && page != PAGE_CV && page != PAGE_GLOBAL && (page != PAGE_PLAY || (!PlayMulti() && !MorphPicked()))) gfxInvert(x + 1, 11, 14, 8);
    }
  }

  FLASHMEM bool MorphPicked() const {
#ifdef JF_FX
    return play_set == PS_MORPH;
#else
    return false;
#endif
  }

  // A 3 x 5 pixel 1 or 2 (smaller than the font, so "3" and a small "1" can't read as 31).
  FLASHMEM void TinyDigit(int x, int y, int d) const {
    if (d == 1) { gfxPixel(x, y + 1); gfxRect(x + 1, y, 1, 5); gfxRect(x, y + 4, 3, 1); }
    else { gfxRect(x, y, 3, 1); gfxPixel(x + 2, y + 1); gfxRect(x, y + 2, 3, 1); gfxPixel(x, y + 3); gfxRect(x, y + 4, 3, 1); }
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
      case P_SKEW: return jf::JM_SKEW;
      case P_ATT:  return jf::JM_ATTACK;
      case P_DEC:  return jf::JM_DECAY;
      case P_DRIFT: return jf::JM_DRIFT;
      default: return -1;
    }
  }

  // ---- scope (CV lanes) ---------------------------------------------------------
  // The scope draws one cycle of a lane's shape from its live settings (CV included), the
  // way SyncLFO does: it is worked out, not recorded, so it costs no memory. Level and offset
  // scale it; the top and bottom of the scope are +10 V and -10 V. A dotted line through the
  // wave marks where the lane is now (v8.0; the SCOPE page's last field switches it to a tick).
  // A second lane can be drawn dotted, at its own speed against this one.
  FLASHMEM bool HasScope(int l) const {
    return l >= 0 && l < jf::kLanes && engine.lane[l].type == jf::TYPE_CV && engine.lane[l].shape != jf::SHAPE_PITCH;
  }
  // A kit load or a type change can leave the SCOPE page on a lane that has no scope.
  FLASHMEM void FixPage() {
    if (lane_page == LP_SCOPE && !HasScope(lane_sel)) { lane_page = LP_SOUND; cursor = lp_cursor[LP_SOUND]; isEditing = false; }
  }
  // The page really shown: SCOPE falls back to SOUND on a lane that has no scope.
  FLASHMEM int ShownPage() const { return (lane_page == LP_SCOPE && !HasScope(lane_sel)) ? (int)LP_SOUND : (int)lane_page; }

  FLASHMEM float LaneRate(int l) const {                // cycles per beat, its leader's when following
    const jf::Ratio &r = jf::kRatios[engine.eff[engine.LeaderOf(l)].ratio];
    return (float)r.num / (float)r.den;
  }
  FLASHMEM int ScopeY(int l, uint32_t ph, int mid, int half) const {
    const jf::LaneSettings &ls = engine.eff[l];
    const int32_t v = jf::Engine::EvalShape(ls, engine.st[l], ph);
    const int32_t lv = (int32_t)((int64_t)ls.level * engine.LevelGain(l) / 65536);   // a riser on its way up
    int32_t t = ls.offset * 32767 / 100 + lv * v / 100;   // -10 V..+10 V = -32767..32767
    t = constrain(t, -32767, 32767);
    return mid - t * half / 32767;
  }
  // x0, w: where and how wide; y_top..y_bot: the +-10 V span; dotted: lane to draw dotted (-1 none)
  FLASHMEM void DrawScope(int x0, int w, int y_top, int y_bot, int l, int dotted, bool ticks) const {
    const int mid = (y_top + y_bot) / 2, half = (y_bot - y_top) / 2;
    const float pa = (float)engine.st[l].phase * (1.0f / 4294967296.0f);
    float k = 0.0f, pb = 0.0f;
    if (dotted >= 0) { k = LaneRate(dotted) / LaneRate(l); pb = (float)engine.st[dotted].phase * (1.0f / 4294967296.0f); }
    int prev = mid;
    for (int x = 0; x < w; ++x) {
      const uint32_t ph = (uint32_t)(((uint64_t)x << 32) / (uint32_t)w);
      const int y = ScopeY(l, ph, mid, half);
      if (x > 0) gfxLine(x0 + x - 1, prev, x0 + x, y); else gfxPixel(x0, y);
      prev = y;
      if (dotted >= 0 && (x & 1) == 0) {                // the other lane, where it will be at this point
        float f = pb + ((float)x / (float)w - pa) * k;
        f -= floorf(f);
        gfxPixel(x0 + x, ScopeY(dotted, (uint32_t)(f * 4294967295.0f), mid, half));
      }
    }
    const int xa = x0 + (int)(((uint64_t)engine.st[l].phase * (uint32_t)w) >> 32);
    if (!scope_tick) {                                    // v8.0 default: a dotted line through the wave at "now"
      for (int y = y_top; y <= y_bot; y += 2) gfxPixel(xa, y);
    } else if (ticks) {                                   // full scope: a tick above the "now" column
      gfxLine(xa, y_top - 2, xa, y_top);                  // (the dotted lane is placed against this one)
    } else {
      gfxPixel(xa, y_top); gfxPixel(xa, y_bot);           // mini scope: a dot at each edge
    }
  }

  // SCOPE page (v7.8): two rows of settings, then a full-size scope (y 24..62, 0 V line at 43).
  //   "5 RT/4      SINE   +6"   lane, ratio (a follower shows FL and its leader), shape, dotted lane
  //   "LV50   OF0    WD50"      level, offset, width ... and while the cursor is on attack, decay or
  //   "AK50   DK50   SK+20"     skew, the second row shows those three instead
  //   "NOW LINE" / "NOW TICK"    (v8.0) on the last field: how both scopes mark "now"; a right press switches
  // The cursor goes ratio, shape, dotted lane, level, offset, width, attack, decay, skew, now mark. The codes
  // are the manual's. Columns hold the widest values (RT/16384, LV-100, SK-100).
  enum ScopeField : int8_t { SF_RATIO, SF_SHAPE, SF_VS, SF_LEVEL, SF_OFFSET, SF_WIDTH, SF_ATT, SF_DEC, SF_SKEW, SF_MARK, SF_COUNT };
  FLASHMEM int ScopeFirst() const { return engine.LeaderOf(lane_sel) != lane_sel ? SF_SHAPE : SF_RATIO; }   // a follower has no ratio
  // One field: print it at x, y; if it is the cursor, invert exactly its text (blinking while editing).
  FLASHMEM void ScopeText(int f, int cur, int x, int y, const char *t) const {
    gfxPrint(x, y, t);
    int n = 0; for (const char *c = t; *c; ++c) ++n;
    if (f == cur && (!isEditing || CursorBlink())) gfxInvert(x - 1, y - 1, n * 6 + 1, 10);
  }
  FLASHMEM void ScopeNum(int f, int cur, int x, const char *code, int v, bool plus) const {
    ValText t; t.Add(code); if (plus && v > 0) t.Add("+"); t.Add(v); ScopeText(f, cur, x, 11, t.b);
  }
  FLASHMEM void DrawScopePage() const {
    const jf::LaneSettings &l = engine.lane[lane_sel];
    const int cur = scope_cursor < ScopeFirst() ? ScopeFirst() : scope_cursor;
    gfxPrint(0, 1, lane_sel + 1);
    {                                                     // columns hold the widest values
      ValText r; const int pl = engine.LeaderOf(lane_sel);
      if (pl != lane_sel) { r.Add("FL"); r.Add(pl + 1); }
      else { r.Add("RT"); r.Ratio(jf::kRatios[l.ratio]); }
      ScopeText(SF_RATIO, cur, 12, 1, r.b);               // RT/16384: x 12..59
    }
    ScopeText(SF_SHAPE, cur, 66, 1, jf::kShapeNames[l.shape]);   // SQUARE: x 66..101
    {
      ValText v; if (scope_vs) { v.Add("+"); v.Add((int)scope_vs); } else v.Add("--");
      ScopeText(SF_VS, cur, 108, 1, v.b);
    }
    if (cur == SF_MARK) {                                 // row 2 (v8.0): how "now" is marked; a right press switches it
      ScopeText(SF_MARK, cur, 0, 11, scope_tick ? "NOW TICK" : "NOW LINE");
    } else if (cur >= SF_ATT) {                           // row 2: attack, decay, skew
      ScopeNum(SF_ATT, cur, 0, "AK", l.att, false);
      ScopeNum(SF_DEC, cur, 42, "DK", l.dec, false);
      ScopeNum(SF_SKEW, cur, 84, "SK", l.skew, true);
    } else {                                              // row 2: level, offset, width
      ScopeNum(SF_LEVEL, cur, 0, "LV", l.level, false);
      ScopeNum(SF_OFFSET, cur, 42, "OF", l.offset, false);
      ScopeNum(SF_WIDTH, cur, 84, "WD", l.width, false);
    }
    gfxLine(0, 20, 127, 20);
    for (int x = 0; x < 128; x += 4) gfxPixel(x, 43);  // 0 V
    const int vs = (scope_vs >= 1 && HasScope(scope_vs - 1)) ? scope_vs - 1 : -1;
    DrawScope(0, 128, 24, 62, lane_sel, vs, true);
  }
  FLASHMEM void EditScope(int f, int dir) {
    jf::LaneSettings &l = engine.lane[lane_sel];
    switch (f) {
      case SF_RATIO:  if (ScopeFirst() == SF_RATIO) EditLane(P_RATIO, dir); break;
      case SF_LEVEL:  EditLane(P_LEVEL, dir); break;
      case SF_OFFSET: EditLane(P_OFFSET, dir); break;
      case SF_SHAPE: {                                    // every CV shape but PITCH (no scope)
        int i = jf::ShapeOrderIndex(l.shape) + (dir > 0 ? 1 : -1);
        i = constrain(i, 0, jf::SHAPE_COUNT - 1);
        if (jf::kShapeOrder[i] != jf::SHAPE_PITCH) l.shape = jf::kShapeOrder[i];
      } break;
      case SF_WIDTH: EditLane(P_WIDTH, dir); break;
      case SF_ATT:   EditLane(P_ATT, dir); break;
      case SF_DEC:   EditLane(P_DEC, dir); break;
      case SF_SKEW:  EditLane(P_SKEW, dir); break;
      case SF_VS: {                                       // the next CV lane that way, or none
        int v = scope_vs;
        for (int k = 0; k < jf::kLanes + 1; ++k) {
          v = constrain(v + (dir > 0 ? 1 : -1), 0, jf::kLanes);
          if (v == 0 || (v != lane_sel + 1 && HasScope(v - 1))) break;
        }
        if (v == 0 || (v != lane_sel + 1 && HasScope(v - 1))) scope_vs = (int8_t)v;
      } break;
      default: break;
    }
  }

  // ---- PLAY page (v7.3) ---------------------------------------------------------------
  // The live page: one setting at a time for all 8 lanes, changed with one turn while adjusting.
  //   y 20-28   the selected lane's pattern
  //   y 31-51   one column per lane: a bar (value), a seed fingerprint (Seed: 16 squares = the
  //             16 bits of the seed, a dotted line under it = a new seed waits for the bar, a
  //             frame = locked) or a box (X drop: filled = in the X group). A dot = not used by
  //             this lane. A line at y 51 marks each lane the knob acts on (the lane, every lane, or a group's).
  //   y 55      the setting's full name and the selected lane's value (or ALL, G1, G2, "G1 EMPTY")
  // Pattern settings (Seed, Density, Drift, Loop, Probability, Tie, Energy, Space) act on a
  // follower's leader. The left-knob order is below; Steps is on the PATTERN page only. The macros
  // stay in jf::MacroId order (macro m is PS_ENERGY + m), and Morph (FX build) is always last.
  enum PlaySet : int8_t { PS_SEED, PS_DENS, PS_DRIFT, PS_LOOP, PS_PROB, PS_TIE, PS_RANGE, PS_SLIDE, PS_REPEAT, PS_OCTJ, PS_XDROP,
                          PS_ENERGY, PS_CHAOS, PS_SPACE, PS_FOCUS,
#ifdef JF_FX
                          PS_MORPH,                       // FX morph: the whole mix, no lanes
#endif
                          PS_COUNT };
  FLASHMEM static const char *PlayName(int ps) {
    static const char *const n[PS_COUNT] JF_FLASH(play_names) = { "Seed", "Density", "Drift", "Loop", "Probability", "Tie", "Range",
                                             "Slide", "Repeat", "Octave jump", "X drop", "Energy", "Chaos", "Space", "Focus",
#ifdef JF_FX
                                             "Morph",
#endif
                                           };
    return ps >= 0 && ps < PS_COUNT ? n[ps] : "?";
  }
  // The lane a PLAY setting changes for column l, or -1 if that lane does not use it.
  FLASHMEM int PlayTarget(int ps, int l) const {
    const int pl = engine.LeaderOf(l);
    const jf::LaneSettings &L = engine.lane[l], &P = engine.lane[pl];
    const bool pitch = L.type == jf::TYPE_CV && L.shape == jf::SHAPE_PITCH;
    const bool lpitch = P.type == jf::TYPE_CV && P.shape == jf::SHAPE_PITCH;
    switch (ps) {
      case PS_SEED: case PS_PROB: case PS_LOOP: return pl;
      case PS_DENS: case PS_DRIFT: return P.src == jf::SRC_3PO ? pl : -1;
      case PS_TIE: return (P.type != jf::TYPE_CV || lpitch) ? pl : -1;
      case PS_RANGE: case PS_SLIDE: case PS_REPEAT: case PS_OCTJ: case PS_FOCUS: return pitch ? l : -1;
      case PS_XDROP: return l;
      case PS_ENERGY: case PS_SPACE: return pl;           // pattern settings: on the leader
      case PS_CHAOS:                                      // drift (own 3PO pattern) and the pitch extras
        return ((pl == l && L.src == jf::SRC_3PO) || pitch) ? l : -1;
      default: return -1;
    }
  }
  FLASHMEM int PlayValue(int ps, int t, int &max) const {
    const jf::LaneSettings &L = engine.lane[t];
    max = 100;
    switch (ps) {
      case PS_DENS:   max = 7; return L.density;          // 0 sparsest .. 7 every step
      case PS_LOOP:   max = 32; return L.loop;            // 0 = OFF
      case PS_PROB:   return L.prob;
      case PS_DRIFT:  return L.drift;
      case PS_TIE:    return L.tie;
      case PS_RANGE:  max = 24; return L.range;           // highest scale degree; 0 = root only
      case PS_SLIDE:  return L.slew;
      case PS_REPEAT: return L.repeat;
      case PS_OCTJ:   return L.octj;
      case PS_XDROP:  max = 1; return L.xdrop;
      case PS_ENERGY: case PS_CHAOS: case PS_SPACE: case PS_FOCUS: return MacroAmount(ps - PS_ENERGY, t);
      default:        max = 1; return 0;
    }
  }
  FLASHMEM void PlayEdit(int t, int dir) {
    jf::LaneSettings &L = engine.lane[t];
    switch (play_set) {
      case PS_SEED:   if (dir > 0) engine.RollSeed(t); else engine.UndoSeed(t); break;
      case PS_DENS:   L.density = (uint8_t)constrain(L.density + dir, 0, 7); break;
      case PS_LOOP:   L.loop   = (uint8_t)constrain(L.loop + dir, 0, 32); break;
      case PS_PROB:   L.prob   = (uint8_t)constrain(L.prob + dir, 0, 100); break;
      case PS_DRIFT:  L.drift  = (uint8_t)constrain(L.drift + dir, 0, 100); break;
      case PS_TIE:    L.tie    = (uint8_t)constrain(L.tie + dir, 0, 100); break;
      case PS_RANGE:  L.range  = (uint8_t)constrain(L.range + dir, 0, 24); break;
      case PS_SLIDE:  L.slew   = (uint8_t)constrain(L.slew + dir, 0, 100); break;
      case PS_REPEAT: L.repeat = (uint8_t)constrain(L.repeat + dir, 0, 100); break;
      case PS_OCTJ:   L.octj   = (uint8_t)constrain(L.octj + dir, 0, 100); break;
      case PS_XDROP:  L.xdrop  = dir > 0 ? 1 : 0; break;
      case PS_ENERGY: case PS_CHAOS: case PS_SPACE: case PS_FOCUS:
        MacroSet(play_set - PS_ENERGY, t, constrain(MacroAmount(play_set - PS_ENERGY, t) + dir, 0, 100)); break;
      default: break;
    }
  }
  // ---- randomise (v8.0: left press) ------------------------------------------------------------
  // The app's own random numbers: an LCG stirred with the clock and the CV inputs' ADC noise, then
  // hashed. (Seed rolls keep using the engine's own source.)
  FLASHMEM uint32_t Rand() {
    rnd_ = rnd_ * 1664525u + 1013904223u + engine.ticks + (uint32_t)engine.cv_in[rnd_ >> 29];
    uint32_t x = rnd_;
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return x;
  }
  FLASHMEM int RandIn(int lo, int hi) { return lo + (int)(Rand() % (uint32_t)(hi - lo + 1)); }
  // One random value for the current setting, inside musical limits that never silence a lane:
  // Density 1-6, Drift 0-50, Loop OFF/2/4/8/16, Probability 40-100, Tie 0-60, Range 0-14 (two octaves
  // of a 7-note scale), Slide 0-80, Repeat and Octave jump 0-50, X drop in or out, Energy, Chaos and
  // Focus 0-100 %, Space 0-60 % (5 % steps).
  FLASHMEM int PlayRandValue() {
    switch (play_set) {
      case PS_DENS:   return RandIn(1, 6);
      case PS_DRIFT:  return RandIn(0, 50);
      case PS_LOOP:   { const int k = RandIn(0, 4); return k ? (1 << k) : 0; }
      case PS_PROB:   return RandIn(40, 100);
      case PS_TIE:    return RandIn(0, 60);
      case PS_RANGE:  return RandIn(0, 14);
      case PS_SLIDE:  return RandIn(0, 80);
      case PS_REPEAT: case PS_OCTJ: return RandIn(0, 50);
      case PS_XDROP:  return RandIn(0, 1);
      case PS_ENERGY: case PS_CHAOS: case PS_FOCUS: return RandIn(0, 100 / kMacroStep) * kMacroStep;
      case PS_SPACE:  return RandIn(0, 60 / kMacroStep) * kMacroStep;
      default:        return 0;
    }
  }
  // Left press: every target lane gets its own random value (Seed: a roll, which waits for the bar).
  // On one lane the new value always differs from the old, so a press always changes something.
  FLASHMEM void PlayRandom() {
    play_snap_ok = false;
    int8_t t[jf::kLanes]; const int n = PlayTargets(t);
    for (int k = 0; k < n; ++k) {
      if (play_set == PS_SEED) { engine.RollSeed(t[k]); continue; }
      int mx = 1; const int cur = PlayValue(play_set, t[k], mx);
      int v = PlayRandValue();
      for (int tries = 0; n == 1 && v == cur && tries < 32; ++tries) v = PlayRandValue();
      if (play_set == PS_XDROP) engine.lane[t[k]].xdrop = (uint8_t)v;
      else PlaySet(t[k], v);
    }
  }
  // Right turn while picking: lanes 1-8, then ALL, G1, G2 (held at both ends).
  FLASHMEM void PlayPick(int dir) {
    int p = play_grp ? jf::kLanes + play_grp : (play_all ? jf::kLanes : lane_sel);
    p = constrain(p + (dir > 0 ? 1 : -1), 0, jf::kLanes + 2);
    play_all = p == jf::kLanes;
    play_grp = (int8_t)(p > jf::kLanes ? p - jf::kLanes : 0);
    if (p < jf::kLanes) lane_sel = (int8_t)p;
  }
  // Every lane the turn or press acts on: the selected one, all 8 on ALL, or a group's lanes on G1 /
  // G2 (each target once, so a leader with two followers moves once). On ALL or a group each lane
  // moves by the same amount.
  FLASHMEM bool PlayMulti() const { return play_all || play_grp; }
  FLASHMEM bool PlayCovers(int l) const {               // is column l acted on?
    if (play_all) return true;
    if (play_grp) return (play_grp_mask[play_grp - 1] >> l) & 1;
    return l == lane_sel;
  }
  FLASHMEM int LaneGroup(int l) const {                 // 0 none, 1 G1, 2 G2
    return ((play_grp_mask[0] >> l) & 1) ? 1 : (((play_grp_mask[1] >> l) & 1) ? 2 : 0);
  }
  FLASHMEM int PlayTargets(int8_t *out) const {
    uint8_t done = 0; int n = 0;
    for (int l = 0; l < jf::kLanes; ++l) {
      if (!PlayCovers(l)) continue;
      const int t = PlayTarget(play_set, l);
      if (t < 0 || ((done >> t) & 1)) continue;
      done |= (uint8_t)(1u << t);
      out[n++] = (int8_t)t;
    }
    return n;
  }
  // ---- macros (v7.9) ----------------------------------------------------------------------
  // One turn moves several settings. Each lane has an amount, 0..100 % (0 = the settings as they
  // were). The first turn up from 0 remembers the lane's settings (the base); every turn then sets
  //   setting = base + (aim - base) * amount / 100
  // so turning back to 0 puts the base back exactly. Editing one of the settings
  // anywhere else (or another macro, or a kit load) makes the amount read 0 and the next turn starts
  // from the new values. Nothing is saved: a save keeps the sound, the amounts start at 0.
  // The rules (which settings, which aims) are the engine's, shared with CV on a macro (v8.1): see
  // "macros" in JF_Engine.h. Energy, Chaos, Space, Focus.
  static constexpr int kMacroStep = 5;
  FLASHMEM static bool IsMacro(int ps) { return ps >= PS_ENERGY && ps <= PS_FOCUS; }
  FLASHMEM void MacroGet(int m, int t, uint8_t *v) const { jf::Engine::MacroGet(m, engine.lane[t], v); }
  FLASHMEM void MacroCalc(int m, int t, const uint8_t *b, int amt, uint8_t *v) const {
    engine.MacroCalc(m, t, engine.lane[t], b, amt, v);
  }
  FLASHMEM void MacroPut(int m, int t, const uint8_t *v) { jf::Engine::MacroPut(m, engine.lane[t], v); }
  // The amount, or 0 if the settings no longer match it (edited somewhere else).
  FLASHMEM int MacroAmount(int m, int t) const {
    const int amt = macro_amt[m][t];
    if (amt <= 0) return 0;
    uint8_t want[3], now[3];
    MacroCalc(m, t, macro_base[m][t], amt, want);
    MacroGet(m, t, now);
    return (want[0] == now[0] && want[1] == now[1] && want[2] == now[2]) ? amt : 0;
  }
  FLASHMEM void MacroSet(int m, int t, int amt) {
    if (MacroAmount(m, t) == 0) { MacroGet(m, t, macro_base[m][t]); macro_amt[m][t] = 0; }   // start from now
    amt = constrain(amt, 0, 100);
    uint8_t v[3];
    MacroCalc(m, t, macro_base[m][t], amt, v);
    MacroPut(m, t, v);
    macro_amt[m][t] = (int8_t)amt;
  }

  // The CV setting (jf::ModParam) behind a PLAY setting, or -1 (Loop and X drop have none).
  FLASHMEM static int PlayMod(int ps) {
    switch (ps) {
      case PS_SEED: return jf::JM_SEED;   case PS_DENS: return jf::JM_DENSITY;
      case PS_PROB: return jf::JM_PROB;   case PS_TIE: return jf::JM_TIE;
      case PS_RANGE: return jf::JM_RANGE; case PS_SLIDE: return jf::JM_SLEW;
      case PS_REPEAT: return jf::JM_REPEAT; case PS_OCTJ: return jf::JM_OCTJ;
      case PS_DRIFT: return jf::JM_DRIFT;
      case PS_ENERGY: case PS_CHAOS: case PS_SPACE: case PS_FOCUS: return jf::JM_MACRO0 + (ps - PS_ENERGY);
      default: return -1;
    }
  }
  // What lane t plays for PLAY setting ps (v8.2): the CV-moved copy (Engine::eff). For a macro, the knob
  // amount k and the CV amount c push the same settings one after the other, so together they move
  // them 1 - (1 - k)(1 - c) of the way: 40 % and 50 % play as 70 %.
  FLASHMEM int PlayLive(int ps, int t) const {
    const jf::LaneSettings &E = engine.eff[t];
    switch (ps) {
      case PS_DENS:   return E.density;  case PS_LOOP:   return E.loop;
      case PS_PROB:   return E.prob;     case PS_DRIFT:  return E.drift;
      case PS_TIE:    return E.tie;      case PS_RANGE:  return E.range;
      case PS_SLIDE:  return E.slew;     case PS_REPEAT: return E.repeat;
      case PS_OCTJ:   return E.octj;
      case PS_ENERGY: case PS_CHAOS: case PS_SPACE: case PS_FOCUS: {
        const int m = ps - PS_ENERGY, k = MacroAmount(m, t), c = engine.cv_macro[t][m];
        return 100 - (100 - k) * (100 - c) / 100;
      }
      default: { int mx; return PlayValue(ps, t, mx); }
    }
  }
  // Does CV move PLAY setting ps on lane t? Its own CV input, or (a plain setting) a macro on CV
  // pushing it away from the knob.
  FLASHMEM bool PlayMoved(int ps, int t) const {
    const int mp = PlayMod(ps);
    if (mp >= 0 && ((engine.modded[t] >> mp) & 1)) return true;
    if (ps == PS_SEED || ps == PS_XDROP || IsMacro(ps)) return false;
    for (int m = 0; m < jf::MC_COUNT; ++m)
      if (engine.cv_macro[t][m]) { int mx; return PlayLive(ps, t) != PlayValue(ps, t, mx); }
    return false;
  }

  // Value range of a number setting on PLAY.
  FLASHMEM static void PlayRange(int ps, int &lo, int &hi) {
    lo = 0;
    hi = ps == PS_DENS ? 7 : (ps == PS_LOOP ? 32 : (ps == PS_RANGE ? 24 : 100));
  }
  // Set a number setting to an absolute value.
  FLASHMEM void PlaySet(int t, int v) {
    jf::LaneSettings &L = engine.lane[t];
    switch (play_set) {
      case PS_DENS:   L.density = (uint8_t)v; break;
      case PS_LOOP:   L.loop   = (uint8_t)v; break;
      case PS_PROB:   L.prob   = (uint8_t)v; break;
      case PS_DRIFT:  L.drift  = (uint8_t)v; break;
      case PS_TIE:    L.tie    = (uint8_t)v; break;
      case PS_RANGE:  L.range  = (uint8_t)v; break;
      case PS_SLIDE:  L.slew   = (uint8_t)v; break;
      case PS_REPEAT: L.repeat = (uint8_t)v; break;
      case PS_OCTJ:   L.octj   = (uint8_t)v; break;
      case PS_ENERGY: case PS_CHAOS: case PS_SPACE: case PS_FOCUS: MacroSet(play_set - PS_ENERGY, t, v); break;
      default: break;
    }
  }
  // ALL on a number setting: move the group offset, each lane = snapshot + offset, held in range.
  // A new snapshot is taken when there is none, it is of another setting or other lanes, or any lane
  // no longer plays what the snapshot says (it was edited somewhere else). The offset stops once
  // every lane is pinned at the same end, so there are no dead clicks.
  FLASHMEM void PlayTurnAll(const int8_t *t, int n, int dir) {
    int lo, hi, mx = 1; PlayRange(play_set, lo, hi);
    uint8_t mask = 0;
    for (int k = 0; k < n; ++k) mask |= (uint8_t)(1u << t[k]);
    bool ok = play_snap_ok && play_snap_set == play_set && play_snap_mask == mask;
    for (int k = 0; k < n && ok; ++k) {
      const int want = constrain(play_snap[t[k]] + play_off, lo, hi);
      ok = PlayValue(play_set, t[k], mx) == want;
    }
    if (!ok) {
      for (int k = 0; k < n; ++k) play_snap[t[k]] = (int8_t)PlayValue(play_set, t[k], mx);
      play_off = 0; play_snap_ok = true; play_snap_set = play_set; play_snap_mask = mask;
    }
    int smin = hi, smax = lo;
    for (int k = 0; k < n; ++k) { const int v = play_snap[t[k]]; if (v < smin) smin = v; if (v > smax) smax = v; }
    play_off = (int16_t)constrain(play_off + dir, lo - smax, hi - smin);
    for (int k = 0; k < n; ++k)
      PlaySet(t[k], constrain(play_snap[t[k]] + play_off, lo, hi));
  }
  // Short Y on PLAY (v8.0): the setting drops to 0 on the selection (Probability 0, Loop OFF, a macro back
  // to its start...). On ALL or a group the lanes are pinned at 0 with their shape remembered (the same
  // snapshot as a turn), so turning up brings them back in shape. A second Y, while every target still
  // reads 0, puts back the values from before the drop. Seed and X drop: nothing.
  FLASHMEM void PlayZero() {
#ifdef JF_FX
    if (play_set == PS_MORPH) { fx_.MorphClear(false); return; }
#endif
    if (play_set == PS_SEED || play_set == PS_XDROP) return;
    int8_t t[jf::kLanes]; const int n = PlayTargets(t);
    if (!n) return;
    int lo, hi, mx = 1; PlayRange(play_set, lo, hi);
    uint8_t mask = 0; bool at0 = true;
    for (int k = 0; k < n; ++k) { mask |= (uint8_t)(1u << t[k]); at0 &= PlayValue(play_set, t[k], mx) == lo; }
    if (zero_ok && zero_set == play_set && zero_mask == mask && at0) {         // second press: back
      for (int k = 0; k < n; ++k) PlaySet(t[k], zero_val[t[k]]);
      zero_ok = false; play_snap_ok = false;
      return;
    }
    for (int k = 0; k < n; ++k) zero_val[t[k]] = (int8_t)PlayValue(play_set, t[k], mx);
    zero_ok = true; zero_set = play_set; zero_mask = mask;
    if (PlayMulti()) {                                    // snapshot (as a turn would), then the offset to the bottom
      PlayTurnAll(t, n, 0);
      int smax = lo; for (int k = 0; k < n; ++k) if (play_snap[t[k]] > smax) smax = play_snap[t[k]];
      play_off = (int16_t)(lo - smax);
      for (int k = 0; k < n; ++k) PlaySet(t[k], constrain(play_snap[t[k]] + play_off, lo, hi));
    } else {
      play_snap_ok = false;
      PlaySet(t[0], lo);
    }
  }
  FLASHMEM void PlayTurn(int dir) {
    int8_t t[jf::kLanes]; const int n = PlayTargets(t);
    if (IsMacro(play_set)) dir *= kMacroStep;             // macros move 5 % a click
    if (PlayMulti() && play_set != PS_SEED && play_set != PS_XDROP) { if (n) PlayTurnAll(t, n, dir); return; }
    play_snap_ok = false;
    for (int k = 0; k < n; ++k) PlayEdit(t[k], dir);
  }

  FLASHMEM void DrawPlay() const {
    DrawPattern();
#ifdef JF_FX
    if (play_set == PS_MORPH) { DrawMorph(); return; }
#endif
    const bool banner = engine.freakout_at && engine.ticks - engine.freakout_at < 13333;   // 0.8 s
    for (int i = 0; i < jf::kLanes && !banner; ++i) {
      const int x = i * 16;
      if (PlayCovers(i)) gfxRect(x + 2, 51, 12, 1);
      const int t = PlayTarget(play_set, i);
      if (t < 0) { gfxRect(x + 7, 46, 2, 2); continue; }
      if (play_set == PS_SEED) {
        const uint16_t sd = engine.TargetSeed(i);
        for (int b = 0; b < 16; ++b) if ((sd >> b) & 1) gfxRect(x + 3 + (b & 3) * 3, 35 + (b >> 2) * 3, 2, 2);
        if (engine.lane[t].lock) gfxFrame(x + 1, 33, 14, 14);
        if (engine.SeedPending(i)) for (int k = 0; k < 11; k += 2) gfxPixel(x + 3 + k, 48);
      } else if (play_set == PS_XDROP) {
        if (engine.lane[t].xdrop) gfxRect(x + 4, 37, 8, 8); else gfxFrame(x + 4, 37, 8, 8);
      } else {
        int max = 1;
        const int v = PlayValue(play_set, t, max);
        int h = v * 16 / (max > 0 ? max : 1);
        if (v > 0 && h == 0) h = 1;
        gfxRect(x + 4, 48, 8, 1);                         // baseline: this lane uses it
        if (h) gfxRect(x + 5, 48 - h, 6, h);
        if (PlayMoved(play_set, t)) {                     // v8.2: a notch at the value CV makes it play
          const int lv = PlayLive(play_set, t);
          int hp = lv * 16 / (max > 0 ? max : 1);
          if (lv > 0 && hp == 0) hp = 1;
          gfxInvert(x + 3, 48 - hp, 10, 1);
        }
      }
    }
    if (banner) { gfxPrint(37, 37, "FREAKOUT!"); gfxInvert(30, 33, 68, 15); }
    // bottom row: full name, then the value
    gfxPrint(1, 55, PlayName(play_set));
    if (play_adj) { int n = 0; for (const char *c = PlayName(play_set); *c; ++c) ++n; gfxInvert(0, 54, n * 6 + 1, 9); }   // v8.0: inverse = adjusting (right press)
    ValText v;
    if (play_all) v.Add("ALL");
    else if (play_grp) { v.Add(play_grp == 1 ? "G1" : "G2"); if (!play_grp_mask[play_grp - 1]) v.Add(" EMPTY"); }
    else {
      const int t = PlayTarget(play_set, lane_sel);
      if (t < 0) v.Add("--");
      else {
        const jf::LaneSettings &L = engine.lane[t];
        int max = 1;
        // * = CV moves it on this lane (v8.1); then knob > played (v8.2), as the CV page's status line
        const bool moved = PlayMoved(play_set, t);
        if (moved) v.Add("*");
        switch (play_set) {
          case PS_SEED:                                   // the seed keeps its own > (a roll waiting)
            if (L.lock) { v.Add("LOCKED"); break; }
            v.Add((int)L.seed);
            if (engine.SeedPending(t)) { v.Add(">"); v.Add((int)engine.TargetSeed(t)); }
            break;
          case PS_XDROP: v.Add(L.xdrop ? (engine.x_drop ? "OUT" : "ON") : "OFF"); break;
          default:
            AddPlayNum(v, play_set, PlayValue(play_set, t, max));
            if (moved) { v.Add(">"); AddPlayNum(v, play_set, PlayLive(play_set, t)); }
            if (play_set != PS_DENS && play_set != PS_RANGE && play_set != PS_LOOP && play_set != PS_SLIDE) v.Add("%");
            break;                                        // (also the macros' amount)
        }
        int nl = 0; for (const char *c = PlayName(play_set); *c; ++c) ++nl;
        if (nl + v.n > 19 && v.b[v.n - 1] == '%') v.b[--v.n] = 0;   // keep a space after the name: "Probability   *100>100"
      }
    }
    gfxPrint(124 - v.n * 6, 55, v.b);
  }

#ifdef JF_FX
  // PLAY with Morph FX picked: three sets, MORPH (DARK / LIFT), GLITCH (CRUSH / STUTTER) and CHOP
  // (PING-PONG / JUMP), stepped by holding the left knob. Each side uses the whole bar: the left side
  // starts full and shrinks away to the right as the number falls; the right side fills from the
  // left. STUTTER has a centre line and is outlined past it (its reverse half). The thin lines under the
  // bar are the next two sets, when they are not clean. Bars and value show what plays: a * in front of
  // the value = CV moves this set (v8.3).
  FLASHMEM void DrawMorph() const {
    const int m = fx_.morph();
    const bool glitch = fx_.morph_set() == fx::Page::SET_GLITCH;
    gfxFrame(1, 33, 126, 15);
    const int w = abs(m) * 122 / 100;
    if (m < 0 && w) gfxRect(125 - w, 36, w, 9);
    if (m > 0 && !glitch) gfxRect(3, 36, w, 9);
    if (m > 0 && glitch) {                                  // STUTTER: solid to the centre line, then outlined
      gfxRect(3, 36, (m < 50 ? m : 50) * 60 / 50, 9);
      if (m > 50) gfxFrame(65, 36, (m - 50) * 60 / 50, 9);
      gfxRect(63, 31, 2, 19);
    }
    for (int k = 0; k < 2; ++k) {                           // the next two sets: a 1 px line each
      const int o = fx_.morph_other(k), ow = abs(o) * 122 / 100;
      if (ow) gfxRect(o < 0 ? 125 - ow : 3, 49 + k * 2, ow, 1);
    }
    const char *name = fx_.MorphName();
    int nl = 0; for (const char *c = name; *c; ++c) ++nl;
    gfxPrint(2, 55, name);
    if (fx_.locked()) gfxInvert(0, 54, nl * 6 + 3, 9); else gfxFrame(0, 53, nl * 6 + 4, 11);   // inverted = locked
    if (fx_.random_on()) gfxPrint(nl * 6 + 4, 55, "*");
    ValText v;
    if (fx_.cv_moves()) v.Add("*");
    char t[16]; fx_.MorphValue(t, sizeof t); v.Add(t);
    const int room = (126 - (nl * 6 + (fx_.random_on() ? 12 : 6))) / 6;   // keep clear of the name and *
    if (v.n > room && v.b[v.n - 1] == '%') v.b[--v.n] = 0;
    gfxPrint(126 - v.n * 6, 55, v.b);
  }
#endif

  // a short value string, built before printing so it can be right-aligned
  struct ValText {
    char b[24]; int n = 0;
    ValText() { b[0] = 0; }
    void Add(const char *s) { while (*s && n < 23) b[n++] = *s++; b[n] = 0; }
    void Add(int v) {
      char t[12]; int k = 0; unsigned u = v < 0 ? -v : v;
      do { t[k++] = '0' + u % 10; u /= 10; } while (u);
      if (v < 0) t[k++] = '-';
      while (k && n < 23) b[n++] = t[--k];
      b[n] = 0;
    }
    void Ratio(const jf::Ratio &r) {
      if (r.den == 1) { Add("x"); Add((int)r.num); }
      else if (r.num == 1) { Add("/"); Add((int)r.den); }
      else { Add((int)r.num); Add(":"); Add((int)r.den); }
    }
  };
  // and back: the lane setting a CV setting is (-1 for the macros)
  FLASHMEM static int LaneOf(int jm) {
    for (int p = 0; p < P_COUNT; ++p) if (ModOf(p) == jm) return p;
    return -1;
  }
  // The value text the lane pages show for setting p at value v (v8.3: the CV page's status line uses
  // it too): Bank A-D, Trig length 10ms, Skew +20, Octave jump 40% ... unit = false leaves off ms / %.
  FLASHMEM static void AddParamText(ValText &t, int p, int v, bool trig, bool unit = true) {
    switch (p) {
      case P_BANK:  t.Add(kBankNames[v & 3]); return;
      case P_SKEW:  if (v > 0) t.Add("+"); t.Add(v); return;
      case P_WIDTH: t.Add(v); if (trig && unit) t.Add("ms"); return;
      case P_OCTJ: case P_REPEAT: case P_BIAS: case P_ATT: case P_DEC: case P_DRIFT:
        t.Add(v); if (unit) t.Add("%"); return;
      default: t.Add(v); return;
    }
  }
  FLASHMEM static void AddPlayNum(ValText &v, int ps, int n) {   // Loop 0 reads OFF
    if (ps == PS_LOOP && n == 0) v.Add("OFF"); else v.Add(n);
  }

  // full names for the list (codes stay in the docs as a shorthand)
  FLASHMEM static const char *FullName(int p, bool trig) {
    static const char *const names[P_COUNT] JF_FLASH(full_names) = {
      "Type", "Shape", "Follow", "Ratio", "Width", "Level", "Offset", "Phase", "Probability",
      "Source", "Euclid", "Steps", "Pulses", "Rotate", "Density", "Accent", "Tie", "Loop", "Seed",
      "Range", "Transpose", "Octave", "Slide", "Scale", "Root", "Drift", "Lock", "Bank", "Copy seed",
      "Octave jump", "Repeat", "Bias", "Mute", "X drop", "Skew", "Attack", "Decay",
      "Nudge", "Humanize", "Restart", "Riser"
    };
    if (p == P_WIDTH && trig) return "Trig length";
    return p >= 0 && p < P_COUNT ? names[p] : "?";
  }

  // The full name of CV setting p (v8.2: the CV status line and the MOD page), the lane pages' names.
  FLASHMEM static const char *CvName(int p, bool trig) {
    switch (p) {
      case jf::JM_DENSITY: return FullName(P_DENS, false);   case jf::JM_RANGE:  return FullName(P_RANGE, false);
      case jf::JM_PROB:    return FullName(P_PROB, false);   case jf::JM_LEVEL:  return FullName(P_LEVEL, false);
      case jf::JM_OFFSET:  return FullName(P_OFFSET, false); case jf::JM_WIDTH:  return FullName(P_WIDTH, trig);
      case jf::JM_SLEW:    return FullName(P_SLEW, false);   case jf::JM_ACCENT: return FullName(P_ACC, false);
      case jf::JM_TIE:     return FullName(P_TIE, false);    case jf::JM_PULSES: return FullName(P_PULSES, false);
      case jf::JM_SEED:    return FullName(P_SEED, false);   case jf::JM_BANK:   return FullName(P_BANK, false);
      case jf::JM_OCTJ:    return FullName(P_OCTJ, false);   case jf::JM_REPEAT: return FullName(P_REPEAT, false);
      case jf::JM_BIAS:    return FullName(P_BIAS, false);   case jf::JM_SKEW:   return FullName(P_SKEW, false);
      case jf::JM_ATTACK:  return FullName(P_ATT, false);    case jf::JM_DECAY:  return FullName(P_DEC, false);
      case jf::JM_DRIFT:   return FullName(P_DRIFT, false);
      default: return p >= jf::JM_MACRO0 && p < jf::JM_COUNT ? PlayName(PS_ENERGY + (p - jf::JM_MACRO0)) : "?";
    }
  }

  // Does the seed of leader l change anything right now? A 3PO pattern always uses it. A Euclid
  // pattern places its hits without it, so there it only matters for Probability under 100, Tie
  // above 0, Accent above 0 on a TRIG or GATE lane (both rolled on the hits), and the notes or
  // values of a PITCH, RANDOM or SMOOTH lane that plays this pattern (the leader or a follower).
  // Live values, so CV counts. When it is not used, the PATTERN page shows the seed as -- (it is
  // kept, and still edits, rolls and saves).
  FLASHMEM bool SeedUsed(int l) const {
    const jf::LaneSettings &P = engine.eff[l];
    if (P.src == jf::SRC_3PO || P.prob < 100 || P.tie) return true;   // a tie adds a step, on any type
    for (int i = 0; i < jf::kLanes; ++i) {
      if (engine.LeaderOf(i) != l) continue;
      const jf::LaneSettings &L = engine.eff[i];
      if (L.type != jf::TYPE_CV && P.accent) return true;   // accents only change TRIG and GATE levels
      if (L.type == jf::TYPE_CV && (L.shape == jf::SHAPE_PITCH || L.shape == jf::SHAPE_RANDOM || L.shape == jf::SHAPE_SMOOTH_RANDOM))
        return true;
    }
    return false;
  }

  // one row: name on the left, value on the right, whole row inverted under the cursor
  FLASHMEM void DrawLaneParam(int idx, int p, int y) const {
    // a setting moved by CV shows its live value, marked with *
    const int mp = ModOf(p);
    const bool moved = mp >= 0 && ((engine.modded[lane_sel] >> mp) & 1);
    const jf::LaneSettings &l = moved ? engine.eff[lane_sel] : engine.lane[lane_sel];
    static const char *const notes[12] JF_FLASH(notes) = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    gfxPrint(1, y, FullName(p, l.type == jf::TYPE_TRIG));
    ValText v;
    if (moved) v.Add("*");                              // moved by CV (the font has no ~)
    switch (p) {
      case P_TYPE:   v.Add(jf::kTypeNames[l.type]); break;
      case P_SHAPE:  v.Add(jf::kShapeNames[l.shape]); break;
      case P_FOLLOW: if (l.follow) v.Add((int)l.follow); else v.Add("OFF"); break;
      case P_RATIO:  v.Ratio(jf::kRatios[l.ratio]); break;
      case P_WIDTH:  AddParamText(v, p, l.width, l.type == jf::TYPE_TRIG); break;
      case P_LEVEL:  v.Add((int)l.level); break;
      case P_OFFSET: v.Add((int)l.offset); break;
      case P_PHASE:  v.Add((int)l.phase); break;
      case P_PROB:   v.Add((int)l.prob); break;
      case P_SRC:    v.Add(jf::kSrcNames[l.src]); break;
      case P_EUCLID: v.Add(jf::kEuclid[l.preset].name); break;
      case P_STEPS:  v.Add((int)(l.steps ? l.steps : (l.src == jf::SRC_3PO ? 16 : 0))); break;
      case P_PULSES: v.Add((int)l.pulses); break;
      case P_ROT:    v.Add((int)l.rot); break;
      case P_DENS:   v.Add((int)l.density); break;      // 0 sparsest .. 7 every step (v7.6)
      case P_ACC:    v.Add((int)l.accent); break;
      case P_TIE:    v.Add((int)l.tie); break;
      case P_LOOP:   if (l.loop) v.Add((int)l.loop); else v.Add("OFF"); break;
      case P_SEED:
        if (SeedEntry() && idx == cursor) {               // typing: all 5 digits, the one being set inverted
          v = ValText();
          for (uint32_t dp = 10000; dp; dp /= 10) v.Add((int)((seed_num / dp) % 10));
          break;
        }
        if (!SeedUsed(lane_sel) && !engine.SeedPending(lane_sel) && !(EditMode() && idx == cursor)) {
          v = ValText(); v.Add("--");                     // v8.1: nothing on this lane uses the seed now
          break;
        }
        v.Add((int)l.seed);
        if (engine.SeedPending(lane_sel)) { v.Add(">"); v.Add((int)engine.TargetSeed(lane_sel)); }   // waits for the bar
        break;
      case P_RANGE:  v.Add((int)l.range); break;
      case P_TRANS:  if (l.trans > 0) v.Add("+"); v.Add((int)l.trans); break;
      case P_OCT:    if (l.oct > 0) v.Add("+"); v.Add((int)l.oct); break;
      case P_SLEW:   v.Add((int)l.slew); break;
      case P_OCTJ:   AddParamText(v, p, l.octj, false); break;
      case P_REPEAT: AddParamText(v, p, l.repeat, false); break;
      case P_BIAS:   AddParamText(v, p, l.bias, false); break;
      case P_SCALE:  v.Add(OC::scale_names_short[l.scale]); break;
      case P_ROOT:   v.Add(notes[l.root % 12]); break;
      case P_DRIFT:  AddParamText(v, p, l.drift, false); break;
      case P_LOCK:   v.Add(l.lock ? "ON" : "OFF"); break;
      case P_BANK: {                                      // A, or A>B while a switch waits for the next bar's 1
        const int playing = engine.PlayingBank(lane_sel);
        const int want = l.bank & 3;
        if (playing != want) { v.Add(kBankNames[playing]); v.Add(">"); }
        v.Add(kBankNames[want & 3]);
      } break;
      case P_COPY:
        if (EditMode() && idx == cursor) { v.Add(">"); v.Add(kBankNames[copy_to]); }
        else v.Add("-");
        break;
      case P_MUTE:   v.Add(l.mute ? "ON" : "OFF"); break;
      case P_XDROP:  v.Add(l.xdrop ? (engine.x_drop ? "OUT" : "ON") : "OFF"); break;
      case P_SKEW:   AddParamText(v, p, l.skew, false); break;
      case P_ATT:    AddParamText(v, p, l.att, false); break;
      case P_DEC:    AddParamText(v, p, l.dec, false); break;
      case P_NUDGE:  if (l.nudge > 0) v.Add("+"); v.Add((int)l.nudge); v.Add("ms"); break;
      case P_HUMAN:  v.Add((int)l.human); v.Add("ms"); break;
      case P_RESTART: v.Add((int)l.restart); v.Add("%"); break;
      case P_RISER:  if (l.riser) { v.Add(jf::RiserBars(l.riser)); v.Add("BAR"); } else v.Add("OFF"); break;
      default: break;
    }
    gfxPrint(124 - v.n * 6, y, v.b);
    if (SeedEntry() && idx == cursor && p == P_SEED) { gfxInvert(124 - 5 * 6 + seed_digit * 6 - 1, y - 1, 7, 9); return; }
    if (idx == cursor && (!EditMode() || CursorBlink())) gfxInvert(0, y - 1, 126, 9);
  }

  // 4 rows visible; the window follows the cursor, a bar on the right shows where you are
  static constexpr int kRows = 4, kRowY = 31;
  static constexpr int kPageDotX = 52;                  // header page squares (v8.0): x 52, 57, ... 82, one per page
  FLASHMEM void DrawLaneParams() const {
    if (ShownPage() == LP_MOD) { DrawLaneMods(); return; }   // v8.2: the strip names the input in full
    int8_t list[P_COUNT];
    const int n = BuildList(lane_sel, list, ShownPage());
    const int cur = constrain((int)cursor, 0, n - 1);
    const int top = constrain(cur - 1, 0, n > kRows ? n - kRows : 0);
    if (ShownPage() == LP_SOUND && HasScope(lane_sel)) DrawScope(0, 128, 20, 28, lane_sel, -1, false);
    else DrawPattern();
    for (int r = 0; r < kRows && top + r < n; ++r) DrawLaneParam(top + r, list[top + r], kRowY + r * 8);
    if (n > kRows) {                                    // scroll bar, x 127
      const int h = kRows * 8, bh = h * kRows / n < 3 ? 3 : h * kRows / n;
      const int by = kRowY - 1 + (h - bh) * top / (n - kRows);
      gfxRect(127, by, 1, bh);
    }
  }

  // ---- pattern view (y 20..28) -----------------------------------------------------------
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
      if ((snd >> k) & 1) gfxRect(x, 22, pw, 6); else gfxFrame(x, 22, pw, 6);
      if ((a >> k) & 1) gfxRect(x, 20, pw, 1);
      if (((t >> k) & 1) && ((snd >> k) & 1) && k + 1 < len) gfxRect(x + pw, 24, 1, 2);
      if (k == pos) gfxFrame(x - 1, 21, pw + 2, 8);
    }
  }

  FLASHMEM void DrawTrace(uint32_t snd, uint32_t a, uint32_t held, int len, int pos, int width) const {
    const int w = CellW(len), x0 = CellX(len), lo = 27;
    auto top = [&](int k) { return ((a >> k) & 1) ? 20 : 23; };
    int in_hi = ((held >> (len - 1)) & 1) ? top(len - 1) : -1;   // level carried in from the last step
    for (int k = 0; k < len; ++k) {
      const int x = x0 + k * w;
      if (k % 4 == 0) gfxPixel(x, 28);
      if (k == pos) gfxRect(x, 28, w - 1, 1);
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
    gfxRect(x0, 27, w * len, 1);                                // baseline
    for (int k = 0; k < len; ++k) {
      const int x = x0 + k * w, xb = x + (w - bw) / 2;
      if (k == pos) gfxRect(x, 28, w - 1, 1);
      int deg = 0, jump = 0;
      if (!((snd >> k) & 1) || !engine.StepNote(lane_sel, k, deg, jump)) continue;
      const int h = 1 + (range > 0 ? deg * 5 / range : 0);     // 1..6 px
      gfxRect(xb, 27 - h, bw, h);
      if (jump > 0) gfxRect(xb, 20, bw, 1);
      if (jump < 0) gfxRect(xb, 28, bw, 1);
      if ((held >> k) & 1) gfxRect(xb + bw, 27 - h, x + w - xb - bw, 1);   // slide into the next note
    }
  }

  FLASHMEM void DrawBlocks(uint32_t g, uint32_t a, uint32_t t, int len, int pos) const {
    const int w = len <= 16 ? 8 : 4;
    for (int k = 0; k < len; ++k) {
      const int x = 1 + k * w;
      if ((g >> k) & 1) {
        gfxRect(x, ((a >> k) & 1) ? 20 : 22, w - 2, ((a >> k) & 1) ? 7 : 5);
        if ((t >> k) & 1) gfxRect(x + w - 2, 24, 2, 1);
      } else if ((t >> (k == 0 ? len - 1 : k - 1)) & 1) {
        gfxRect(x, 24, w - 2, 1);
      } else {
        gfxPixel(x + w / 2 - 1, 25);
      }
    }
    const int px = 1 + pos * w;
    gfxRect(px, 28, w - 2, 1);
  }


  // ---- CV page ------------------------------------------------------------
  FLASHMEM void PrintTarget(int t) const {
    if (t == 0) gfxPrint("OFF");
    else if (t == jf::kModTargetAll) gfxPrint("ALL");
    else if (t == jf::kModTargetFx) gfxPrint("FX");
    else { gfxPrint("L"); gfxPrint(t); }
  }
  // TG goes OFF, L1-L8, ALL, and FX in the FX build (v8.3)
#ifdef JF_FX
  static constexpr int kModTargetMax = jf::kModTargetFx;
#else
  static constexpr int kModTargetMax = jf::kModTargetAll;
#endif
  // The PM name of slot m: a lane setting, or MO / GL / CH for the FX sets.
  FLASHMEM static const char *ParamCode(const jf::ModSlot &m) {
    static const char *const kFx[jf::kFxSets] JF_FLASH(kFx) = { "MO", "GL", "CH" };
    if (m.target == jf::kModTargetFx) return m.param < jf::kFxSets ? kFx[m.param] : "?";
    return jf::kModInfo[m.param < jf::JM_COUNT ? m.param : 0].name;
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
      const int k = jf::SourceIndex(m, i);
      if (k != i) {                                       // routed: where it reads from, L5 (lane) or J3 (jack)
        gfxPrint(x + 2, 20, k < jf::kLanes ? "J" : "L"); gfxPrint(k % jf::kLanes + 1);
      } else {
        const int mid = x + 8;                            // its own jack: the live level, +-5 V = +-6 px
        int len = engine.cv_in[i] * 6 / (5 * 1536);
        len = constrain(len, -6, 6);
        if (len >= 0) gfxRect(mid, 22, len + 1, 4); else gfxRect(mid + len, 22, -len, 4);
        gfxPixel(mid, 21);
      }
      if (i == cv_sel) gfxInvert(x + 1, 11, 14, 16);
    }
  }

  FLASHMEM void DrawCvCell(int c, int x, int y) const {
    const jf::ModSlot &m = engine.mod[cv_sel];
    gfxPos(x, y);
    switch (c) {
      case C_SOURCE: {
        const int k = jf::SourceIndex(m, cv_sel);
        gfxPrint(k < jf::kLanes ? "SR JACK" : "SR LANE"); gfxPrint(k % jf::kLanes + 1);   // v8.3 names
      } break;
      case C_TARGET: gfxPrint("TG "); PrintTarget(m.target); break;
      case C_PARAM:  gfxPrint("PM "); gfxPrint(ParamCode(m)); break;
      case C_ATTEN:  gfxPrint("AT "); gfxPrint((int)m.atten * 5); gfxPrint("%"); break;
      case C_OFFSET: gfxPrint("OS "); gfxPrint((int)m.offset * 5); gfxPrint("%"); break;
      default: break;
    }
    if (c == cv_cursor && (!EditMode() || CursorBlink())) gfxInvert(x - 1, y - 1, 62, 9);
  }

  // CV page (v8.2): SR TG / PM AT / OS and the source in volts, then what the input does now in full
  // words, the values written as the lane pages write them (v8.3): "L2 Probability 40>72" (knob >
  // played), "L1 Bank A>C", "L3 Trig length 10>12ms" (the unit once, after the played value), a macro
  // "L2 Focus +72%" (how far CV pushes it), an FX set "FX Glitch 0>62" (its position, knob > played).
  // "L2 " is left out when the line would not fit (the TG cell shows the lane). Hold right: recipes.
  FLASHMEM void DrawCvParams() const {
    if (rec_open) { DrawRecipes(); return; }
    const jf::ModSlot &m = engine.mod[cv_sel];
    DrawCvCell(C_SOURCE, 1, 31);  DrawCvCell(C_TARGET, 65, 31);
    DrawCvCell(C_PARAM, 1, 39);   DrawCvCell(C_ATTEN, 65, 39);
    DrawCvCell(C_OFFSET, 1, 47);
    PrintVolts(65, 47, engine.SourceRaw(cv_sel));         // what the input reads, to help patching
    if (m.target == 0) { gfxPrint(1, 55, "NOT USED"); return; }
    ValText pre, v;
    if (m.target == jf::kModTargetFx) {
#ifdef JF_FX
      static const char *const kSet[jf::kFxSets] JF_FLASH(kSet) = { "Morph", "Glitch", "Chop" };
      const int k = m.param < jf::kFxSets ? m.param : 0;
      v.Add("FX "); v.Add(kSet[k]); v.Add(" ");
      v.Add(fx_.set_knob(k)); v.Add(">"); v.Add(fx_.set_pos(k));
#endif
      gfxPrint(1, 55, v.b);
      return;
    }
    const bool all = m.target == jf::kModTargetAll;
    const int l = all ? 0 : m.target - 1;
    const int p = m.param < jf::JM_COUNT ? m.param : 0;
    const bool trig = engine.lane[l].type == jf::TYPE_TRIG;
    if (all) pre.Add("ALL "); else { pre.Add("L"); pre.Add((int)m.target); pre.Add(" "); }
    v.Add(CvName(p, trig));
    v.Add(" ");
    if (p >= jf::JM_MACRO0) { v.Add("+"); v.Add(engine.LiveValue(l, p)); v.Add("%"); }
    else {
      const int lp = LaneOf(p);
      AddParamText(v, lp, engine.KnobValue(l, p), trig, false);
      v.Add(">");
      AddParamText(v, lp, engine.LiveValue(l, p), trig);
    }
    if (pre.n + v.n <= 21) { gfxPrint(1, 55, pre.b); gfxPrint(1 + pre.n * 6, 55, v.b); }
    else gfxPrint(1, 55, v.b);
  }
  FLASHMEM void PrintVolts(int x, int y, int32_t raw) const {   // "+2.5V", one decimal
    const int tv = (int)(raw * 10 / 1536);
    gfxPos(x, y);
    gfxPrint(tv < 0 ? "-" : "+");
    gfxPrint(abs(tv) / 10); gfxPrint("."); gfxPrint(abs(tv) % 10); gfxPrint("V");
  }
  // The recipe list (v8.2): 3 rows, name and route ("BREATHE  L5>EN ALL"), the picked one inverted;
  // the bottom row says what else it does or which input it goes into.
  FLASHMEM void DrawRecipes() const {
    const int top = constrain(rec_cursor - 1, 0, R_COUNT - 3);
    for (int r = 0; r < 3; ++r) {
      const int i = top + r, y = 31 + r * 8;
      gfxPrint(1, y, RecipeName(i));
      jf::ModSlot m; int rebuild;
      ValText v;
      if (!RecipeSlot(i, cv_sel, m, rebuild)) v.Add("--");
      else {
        v.Add("L"); v.Add(jf::SourceIndex(m, cv_sel) - jf::kLanes + 1); v.Add(">");
        v.Add(ParamCode(m)); v.Add(" ");
        if (m.target == jf::kModTargetAll) v.Add("ALL"); else { v.Add("L"); v.Add((int)m.target); }
      }
      gfxPrint(124 - v.n * 6, y, v.b);
      if (i == rec_cursor) gfxInvert(0, y - 1, 126, 9);
    }
    if (R_COUNT > 3) {                                    // scroll bar, x 127
      const int h = 24 * 3 / R_COUNT;
      gfxRect(127, 30 + (24 - h) * top / (R_COUNT - 3), 1, h);
    }
    jf::ModSlot m; int rebuild;
    if (!RecipeSlot(rec_cursor, cv_sel, m, rebuild)) gfxPrint(1, 55, "No pitch lane");
    else if (rec_cursor == R_DUCK) gfxPrint(1, 55, "Lane 8: env on lane 1");
    else if (rec_cursor == R_SONG) gfxPrint(1, 55, "Lane 8: 16-bar ramp");
    else { gfxPrint(1, 55, "Into input "); gfxPrint(cv_sel + 1); }
  }

  // MOD page: one row per CV input, 4 rows visible.
  //   "3 DN A100 O+20"  input 3 moves DN on this lane, attenuverter 100 %, offset +20 %
  //   "3*DN ..."        the input moves DN on ALL lanes
  //   "3 L5"            the input belongs to lane 5 (choose a setting to take it for this lane)
  //   "3 --"            the input is free
  //   "3 FX"            the input steers an FX set (v8.3, FX build)
  //   "... L5" at the end  the input reads lane 5's output (v8.2; "J2" = jack 2)
  // The strip above (v8.2) names the cursor row in full: "Input 3: Probability", "Input 3: on lane 5",
  // "Input 3: not used".
  FLASHMEM void DrawLaneMods() const {
    const int row = mod_cursor / MF_COUNT, field = mod_cursor % MF_COUNT;
    {
      const jf::ModSlot &m = engine.mod[row];
      ValText v; v.Add("Input "); v.Add(row + 1); v.Add(": ");
      if (m.target == jf::kModTargetAll || m.target == lane_sel + 1)
        v.Add(CvName(m.param < jf::JM_COUNT ? m.param : 0, engine.lane[lane_sel].type == jf::TYPE_TRIG));
      else if (m.target == 0) v.Add("not used");
      else if (m.target == jf::kModTargetFx) v.Add("on the FX");
      else { v.Add("on lane "); v.Add((int)m.target); }
      gfxPrint(1, 20, v.b);
    }
    const int top = constrain(row - 1, 0, jf::kLanes - kRows);
    for (int r = 0; r < kRows; ++r) {
      const int i = top + r, y = kRowY + r * 8;
      const jf::ModSlot &m = engine.mod[i];
      const bool all = m.target == jf::kModTargetAll;
      const bool mine = all || m.target == lane_sel + 1;
      gfxPrint(1, y, i + 1);
      if (all) gfxPrint(7, y, "*");
      gfxPos(14, y);
      if (mine) gfxPrint(ParamCode(m));
      else if (m.target == 0) gfxPrint("--");
      else PrintTarget(m.target);
      if (mine) {
        gfxPos(40, y); gfxPrint("A"); gfxPrint((int)m.atten * 5);
        gfxPos(82, y); gfxPrint("O"); if (m.offset > 0) gfxPrint("+"); gfxPrint((int)m.offset * 5);
      }
      const int k = jf::SourceIndex(m, i);
      if (k != i) { gfxPrint(114, y, k < jf::kLanes ? "J" : "L"); gfxPrint(k % jf::kLanes + 1); }   // routed
      if (i == row && (!EditMode() || CursorBlink())) {
        static const int fx[MF_COUNT] = { 13, 39, 81 }, fw[MF_COUNT] = { 20, 38, 32 };   // clear of the source at x 114
        gfxInvert(fx[field], y - 1, fw[field], 9);
      }
    }
  }

  // GLOBAL (v8.3): left x 1, right x 70, rows y 31, 39, 47, 55 (see GlobalParam). KIT and SAVE ask
  // first (LOAD DRUMS? / SAVE?) and say LOADED / SAVED for about a second once done.
  FLASHMEM void DrawGlobal() const {
    static const char *const kSync[SYNC_COUNT] JF_FLASH(kSync) = { "INT", "EXT", "MIDI" };
    static const char *const kMidi[MO_COUNT] JF_FLASH(kMidi) = { "OFF", "TRS", "USB", "BOTH" };
    const int col = G_RESET;                              // the first setting of the right column
    const bool done = g_done >= 0 && engine.ticks - g_done_at < 16667;   // 1 s
    for (int g = 0; g < G_COUNT; ++g) {
      const bool right = g >= col;
      const int x = right ? 70 : 1, y = 31 + (right ? g - col : g) * 8;
      ValText t;
      switch (g) {
        case G_BPM:   t.Add("BPM  "); t.Add(engine.bpm10 / 10); t.Add("."); t.Add(engine.bpm10 % 10); break;
        case G_SWING: t.Add("SWING "); t.Add((int)engine.swing); t.Add("%"); break;
        case G_SYNC:  t.Add("SYNC "); t.Add(kSync[SyncMode()]); break;
        case G_KIT:
          if (g_ask == G_KIT) { t.Add("LOAD "); t.Add(jf::Engine::KitName(kit_sel)); t.Add("?"); }
          else if (done && g_done == G_KIT) t.Add("LOADED");
          else { t.Add("KIT "); t.Add((int)kit_sel + 1); t.Add(" "); t.Add(jf::Engine::KitName(kit_sel)); }
          break;
        case G_MIDI:  t.Add("MIDI "); t.Add(kMidi[midi_out_ & 3]); break;
        case G_RESET: t.Add("RESET"); break;
        case G_BANK: {
          t.Add("BANK ");
          bool same = true;
          for (int i = 1; i < jf::kLanes; ++i) same &= engine.lane[i].bank == engine.lane[0].bank;
          t.Add(same ? kBankNames[engine.lane[0].bank & 3] : "*");
        } break;
        case G_SAVE:  t.Add(g_ask == G_SAVE ? "SAVE?" : (done && g_done == G_SAVE ? "SAVED" : "SAVE v" JF_APP_VERSION)); break;
        default: break;
      }
      gfxPrint(x, y, t.b);
      const int w = right ? t.n * 6 + 1 : 68;
      if (g == gcursor && (!EditMode() || CursorBlink())) gfxInvert(x - 1, y - 1, w, 9);
    }
  }
};

constexpr const char *AppJansFreakout::kBankNames[4];

FLASHMEM void AppJansFreakout::Init() {
  BaseStart();
}

FLASHMEM size_t AppJansFreakout::SaveAppData(util::StreamBufferWriter &s) const {
  uint8_t ver = kVersion;
  int16_t bpm = (int16_t)engine.bpm10;
  uint8_t sync = (uint8_t)SyncMode();                   // format 10: 0 INT, 1 EXT, 2 MIDI
  uint8_t mo = midi_out_;                               // format 10: MIDI OUT (the old PPQN byte)
  s.Write(ver); s.Write(bpm); s.Write(sync); s.Write(mo);
  for (int i = 0; i < jf::kLanes; ++i) {
    const jf::LaneSettings &l = engine.lane[i];
    s.Write(l.shape); s.Write(l.ratio); s.Write(l.width); s.Write(l.level);
    s.Write(l.offset); s.Write(l.phase); s.Write(l.prob); s.Write(l.steps);
    s.Write(l.pulses); s.Write(l.rot); s.Write(l.preset); s.Write(l.loop);
    s.Write(l.seed); s.Write(l.mute);
    uint8_t dn = (uint8_t)(7 + l.density);              // stored the old way (7..14), as since format 8
    s.Write(l.type); s.Write(l.src); s.Write(dn); s.Write(l.accent);
    s.Write(l.tie); s.Write(l.range); s.Write(l.trans); s.Write(l.oct);
    s.Write(l.slew); s.Write(l.follow); s.Write(l.scale); s.Write(l.root);
    s.Write(l.drift); s.Write(l.lock);
    for (int b = 0; b < 4; ++b) { uint16_t v = engine.BankSeed(i, b); s.Write(v); }
    s.Write(l.bank);
    s.Write(l.octj); s.Write(l.repeat); s.Write(l.bias);
    s.Write(l.xdrop); s.Write(l.skew);
    s.Write(l.att); s.Write(l.dec);
  }
  for (int i = 0; i < jf::kLanes; ++i) {
    const jf::ModSlot &m = engine.mod[i];
    s.Write(m.target); s.Write(m.param); s.Write(m.atten); s.Write(m.offset);
  }
  // format 9 (v8.2): where each input reads from, the PLAY groups, the SCOPE now mark
  for (int i = 0; i < jf::kLanes; ++i) s.Write(engine.mod[i].src);
  s.Write(play_grp_mask[0]); s.Write(play_grp_mask[1]);
  uint8_t tick = scope_tick ? 1 : 0; s.Write(tick);
  // format 10 (v8.3): swing, each lane's feel, the PLAY macro amounts (with the settings each started
  // from, so the knob comes back to them), and every locked pattern exactly as it plays
  s.Write(engine.swing);
  for (int i = 0; i < jf::kLanes; ++i) {
    const jf::LaneSettings &l = engine.lane[i];
    s.Write(l.nudge); s.Write(l.human); s.Write(l.restart); s.Write(l.riser);
  }
  for (int m = 0; m < jf::MC_COUNT; ++m)
    for (int i = 0; i < jf::kLanes; ++i) {
      int8_t amt = (int8_t)MacroAmount(m, i);             // 0 when the settings were edited since
      s.Write(amt);
      for (int k = 0; k < 3; ++k) s.Write(macro_base[m][i][k]);
    }
  for (int i = 0; i < jf::kLanes; ++i) {
    jf::Engine::PatternSave ps = {};
    uint8_t locked = engine.GetPattern(i, ps) ? 1 : 0;
    s.Write(locked);
    s.Write(ps.gate); s.Write(ps.acc); s.Write(ps.tie); s.Write(ps.len); s.Write(ps.seed);
    for (int k = 0; k < 32; ++k) s.Write(ps.gen[k]);
  }
  return s.written();
}

FLASHMEM size_t AppJansFreakout::RestoreAppData(util::StreamBufferReader &s) {
  uint8_t ver = s.Read<uint8_t>();
  if (ver < 2 || ver > kVersion) return s.read();       // blank or unknown data: keep the defaults

  int16_t bpm = 1200; s.Read(bpm);
  uint8_t sync = s.Read<uint8_t>();
  uint8_t mo = s.Read<uint8_t>();                       // before format 10: the EXT pulses a beat (now always 4)
  engine.SetBpm10(bpm);
  if (ver >= 10) { SetSyncMode(sync < SYNC_COUNT ? (int)sync : (int)SYNC_INT); midi_out_ = mo < MO_COUNT ? mo : (uint8_t)MO_OFF; }
  else { SetSyncMode(sync ? SYNC_EXT : SYNC_INT); midi_out_ = MO_OFF; }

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
    uint8_t xdrop = 0; int8_t skew = 0;
    if (ver >= 7) { xdrop = s.Read<uint8_t>(); skew = s.Read<int8_t>(); }
    uint8_t att = 50, dec = 50;
    if (ver >= 8) { att = s.Read<uint8_t>(); dec = s.Read<uint8_t>(); }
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
    l.density = density <= 14 ? (uint8_t)(density > 7 ? density - 7 : 7 - density) : 0;   // old -7..+7 -> 0..7, same sound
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
    l.xdrop  = xdrop ? 1 : 0;
    l.skew   = constrain(skew, -100, 100);
    l.att    = (att >= 1 && att <= 100) ? att : 50;
    l.dec    = (dec >= 1 && dec <= 100) ? dec : 50;
    l.seed   = seeds[bank];               // SD always shows the selected bank's seed
  }
  for (int i = 0; i < jf::kLanes; ++i) {
    jf::ModSlot &m = engine.mod[i];
    m = jf::ModSlot();                                   // version 2 data has no CV slots
    if (ver >= 3) {
      uint8_t target = s.Read<uint8_t>(), param = s.Read<uint8_t>();
      int8_t atten = s.Read<int8_t>(), offset = s.Read<int8_t>();
      if (ver < 10 && target <= jf::kModTargetAll && param >= jf::JM_DRIFT) ++param;   // the macros moved up one
      m.target = target <= kModTargetMax ? target : 0;
      m.param  = param < (m.target == jf::kModTargetFx ? jf::kFxSets : jf::JM_COUNT) ? param : 0;
      m.atten  = constrain(atten, -40, 40);
      m.offset = constrain(offset, -20, 20);
    }
  }
  play_grp_mask[0] = play_grp_mask[1] = 0;                // formats 2-8: every input on its own jack,
  scope_tick = false;                                     // no groups, the now line
  if (ver >= 9) {
    for (int i = 0; i < jf::kLanes; ++i) {
      const uint8_t src = s.Read<uint8_t>();
      engine.mod[i].src = (src <= jf::kModSources && src != i + 1) ? src : 0;   // its own jack is 0
    }
    const uint8_t g1 = s.Read<uint8_t>(), g2 = s.Read<uint8_t>();
    play_grp_mask[0] = g1; play_grp_mask[1] = (uint8_t)(g2 & ~g1);   // a lane is in one group at most
    scope_tick = s.Read<uint8_t>() != 0;
  }
  // formats 2-9: straight, no feel, macros at 0, locked patterns built again from their seeds
  engine.swing = 50;
  for (int m = 0; m < jf::MC_COUNT; ++m)
    for (int i = 0; i < jf::kLanes; ++i) macro_amt[m][i] = 0;
  bool pats = false;
  jf::Engine::PatternSave pat[jf::kLanes];
  uint8_t has_pat[jf::kLanes] = {};
  if (ver >= 10) {
    const uint8_t sw = s.Read<uint8_t>();
    engine.swing = (uint8_t)constrain(sw, 50, 75);
    for (int i = 0; i < jf::kLanes; ++i) {
      jf::LaneSettings &l = engine.lane[i];
      const int8_t nudge = s.Read<int8_t>();
      const uint8_t human = s.Read<uint8_t>(), restart = s.Read<uint8_t>(), riser = s.Read<uint8_t>();
      l.nudge = (int8_t)constrain(nudge, -jf::kNudgeMax, jf::kNudgeMax);
      l.human = human <= jf::kHumanMax ? human : 0;
      l.restart = restart <= 100 ? restart : 0;
      l.riser = riser <= 3 ? riser : 0;
    }
    // the most each macro's three settings can be (Energy, Chaos, Space, Focus; see MacroGet)
    static const uint8_t kTop[jf::MC_COUNT][3] = { {7, 100, 100}, {100, 100, 100}, {100, 32, 0}, {24, 100, 100} };
    for (int m = 0; m < jf::MC_COUNT; ++m)
      for (int i = 0; i < jf::kLanes; ++i) {
        const int8_t amt = s.Read<int8_t>();
        macro_amt[m][i] = (int8_t)constrain(amt, 0, 100);
        for (int k = 0; k < 3; ++k) {
          const uint8_t b = s.Read<uint8_t>();
          macro_base[m][i][k] = b <= kTop[m][k] ? b : kTop[m][k];
        }
      }
    for (int i = 0; i < jf::kLanes; ++i) {
      jf::Engine::PatternSave &ps = pat[i];
      has_pat[i] = s.Read<uint8_t>();
      s.Read(ps.gate); s.Read(ps.acc); s.Read(ps.tie);
      ps.len = s.Read<uint8_t>(); s.Read(ps.seed);
      for (int k = 0; k < 32; ++k) ps.gen[k] = s.Read<uint8_t>();
      pats = pats || has_pat[i];
    }
  }
  engine.ForgetPatterns();                                // nothing from before the load stays (a locked lane too)
  if (pats)
    for (int i = 0; i < jf::kLanes; ++i)
      if (has_pat[i] && engine.lane[i].lock) engine.SetPattern(i, pat[i]);
  rec_in = -1; rec_lane = -1;                             // a load is not undone by Y
  ApplyScales();
  engine.ResetPosition();
  cursor = 0;
  return s.read();
}

void AppJansFreakout::Process(OC::IOFrame *ioframe) {
  BaseController(ioframe);
#ifdef JF_FX
  // Triggers 3 and 4 throw and repeat from any page; holding Y or X does it on the FX page.
  const bool on_fx = page == PAGE_FX;
  fx_.Tick(ioframe->digital_inputs.raised(OC::DIGITAL_INPUT_3)
             || (on_fx && OC::ui.read_immediate(OC::CONTROL_BUTTON_Y)),
           ioframe->digital_inputs.raised(OC::DIGITAL_INPUT_4)
             || (on_fx && OC::ui.read_immediate(OC::CONTROL_BUTTON_X)),
           engine.BeatSeconds());
#endif
}

FLASHMEM void AppJansFreakout::HandleAppEvent(OC::AppEvent event) {
  mod_clean = 0;                                          // a Z or A chord may have opened a menu
  seed_digit = -1;                                        // and a menu cancels typing a seed
  if (event == OC::APP_EVENT_RESUME) Resume();
#ifdef JF_FX
  if (event == OC::APP_EVENT_RESUME) fx_.Resume();
  if (event == OC::APP_EVENT_SUSPEND) fx_.Suspend();
#endif
}

void AppJansFreakout::Loop() {
#ifdef JF_FX
  fx_.Poll();
  const bool beat = engine.beat != fx_beat_ || !engine.running;   // CV on Glitch and Chop FX changes on the beat
  fx_beat_ = engine.beat;
  fx_.CvUpdate(engine.fx_u, engine.fx_on, beat);
#endif
}

FLASHMEM void AppJansFreakout::GetIOConfig(OC::IOConfig &ioconfig) const {
  ioconfig.digital_inputs[0].set("Clock");
  ioconfig.digital_inputs[1].set("Reset");
  static const char *const kCvNames[jf::kLanes] JF_FLASH(kCvNames) = { "Mod 1", "Mod 2", "Mod 3", "Mod 4", "Mod 5", "Mod 6", "Mod 7", "Mod 8" };
  for (int i = 0; i < jf::kLanes; ++i) ioconfig.cv[i].set(kCvNames[i]);
  for (int i = 0; i < jf::kLanes; ++i)
    ioconfig.outputs[i].set_printf(OC::OUTPUT_MODE_PITCH, "Lane %d", i + 1);
#ifdef JF_FX
  ioconfig.digital_inputs[2].set("FX throw");
  ioconfig.digital_inputs[3].set("FX repeat");
#endif
}

void AppJansFreakout::DrawDebugInfo() const { }

FLASHMEM void AppJansFreakout::DrawMenu() const { BaseView(); }

FLASHMEM void AppJansFreakout::DrawScreensaver() const { BaseScreensaver(); }

FLASHMEM void AppJansFreakout::HandleButtonEvent(const UI::Event &event) {
  FixPage();
  // Z acts on release, short or long; A and the other buttons on a short release (a long left
  // press is the mute; a long A does nothing). A press of another control while Z or A is down
  // makes it a firmware shortcut (app menu, I/O menu, screensaver): that release does nothing.
  const bool released = UI::EVENT_BUTTON_PRESS == event.type || UI::EVENT_BUTTON_LONG_RELEASE == event.type;
  if (UI::EVENT_BUTTON_DOWN == event.type) {
    const uint8_t bit = OC::CONTROL_BUTTON_Z == event.control ? 1 : (OC::CONTROL_BUTTON_A == event.control ? 2 : 0);
    mod_clean = (bit && !mod_clean) ? bit : 0;            // a second key down spoils both
    return;
  }
  if (OC::CONTROL_BUTTON_Z == event.control) {            // Z (bolt): run / stop
    if (released && (mod_clean & 1)) { mod_clean = 0; ToggleRun(); }
    return;
  }
  if (OC::CONTROL_BUTTON_A == event.control) {            // A: previous page (short press only)
    if (UI::EVENT_BUTTON_PRESS == event.type && (mod_clean & 2)) { mod_clean = 0; OnPressA(); }
    if (released) mod_clean = 0;
    return;
  }
  if (UI::EVENT_BUTTON_LONG_PRESS == event.type && OC::CONTROL_BUTTON_Y == event.control) {
    OnHoldY();                                            // hold Y on PLAY: FREAKOUT, or all FX sets clean
    return;
  }
  if (UI::EVENT_BUTTON_LONG_PRESS == event.type && OC::CONTROL_BUTTON_R == event.control) {
    OnHoldR();                                            // hold right: PLAY group, CV recipes, or type a seed on Seed
    return;
  }
  if (UI::EVENT_BUTTON_LONG_PRESS == event.type && OC::CONTROL_BUTTON_L == event.control) {
    OnHoldL();                                            // hold left: mute (no page change on release)
    return;
  }
  if (UI::EVENT_BUTTON_PRESS == event.type) {
    switch (event.control) {
      case OC::CONTROL_BUTTON_L:    OnPressL(); break;
      case OC::CONTROL_BUTTON_R:    OnPressR(); break;
      case OC::CONTROL_BUTTON_B:    OnPressDown(); break;
      case OC::CONTROL_BUTTON_X:    OnPressX(); break;
      case OC::CONTROL_BUTTON_Y:    OnPressY(); break;
      default: break;
    }
  }
}

FLASHMEM void AppJansFreakout::HandleEncoderEvent(const UI::Event &event) {
  mod_clean = 0;
  FixPage();
  if (OC::CONTROL_ENCODER_L == event.control) OnEncoderL(event.value);
  else if (OC::CONTROL_ENCODER_R == event.control) OnEncoderR(event.value);
}
