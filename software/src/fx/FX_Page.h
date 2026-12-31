// Freakout FX as a page of Jan's Freakout. The sequencer keeps running, and the echo
// and repeat follow its tempo. Everything about the page is here; JansFreakout.h only
// has short hooks into it (search for JF_FX). Morph FX, Glitch FX, Chop FX and Space FX, played
// from Jan's PLAY page, live here too.
//
// FX is in the audio path whenever Jan's is the current app, clean until played (so a mono
// input is on both outputs from the start). It leaves when the app menu is opened.
#pragma once
#include <stdio.h>
#include "../AudioIO.h"
#include "FX_Audio.h"

namespace fx {

class Page {
public:
  enum Item : int8_t {
    ITEM_FILTER, ITEM_RESO, ITEM_ECHO, ITEM_FEEDBACK, ITEM_SEND, ITEM_ECHOLVL,
    ITEM_RV_MIX, ITEM_RV_SIZE, ITEM_RV_DECAY, ITEM_RV_TONE, ITEM_RV_PRE, ITEM_RV_GATE,
    ITEM_REPEAT, ITEM_REVERSE, ITEM_LEVEL, ITEM_INPUT, ITEM_KICK, ITEM_COUNT
  };
  static constexpr int kRows = 4;

  // ---- app and page changes ----
  FLASHMEM void Leave() {                   // never leave "dry compare" on behind your back
    selected_ = false;                      // and come back browsing
    params_.bypass = false;
    Apply();
  }
  FLASHMEM void Suspend() {
    selected_ = false;
    OC::AudioIO::SelectFx(false);
  }
  FLASHMEM void Resume() {                  // Jan's opened: FX joins the audio path, clean until played
    OC::AudioIO::OutputStream();            // makes sure the audio path exists
    Apply();
    OC::AudioIO::SelectFx(true);
  }

  // ---- Morph FX (played from Jan's PLAY page) ----
  // Four sets that stack, each one position -100..+100 with 0 = clean: MORPH (DARK / LIFT),
  // GLITCH (CRUSH / STUTTER), CHOP (PING-PONG / JUMP) and SPACE (PLATE / GATED). Holding the
  // left knob steps through them; the controls work on the set showing.
  static constexpr int kSets = 4;
  enum Set : int8_t { SET_MORPH, SET_GLITCH, SET_CHOP, SET_SPACE };
  FLASHMEM void MorphTurn(int dir) {
    if (locked_[set_]) return;
    switch (set_) {
      case SET_GLITCH: pos_[set_] = GlitchStep(pos_[set_], dir); break;
      case SET_CHOP:   pos_[set_] = ChopStep(pos_[set_], dir); break;
      case SET_SPACE:  pos_[set_] = SpaceStep(pos_[set_], dir); break;
      default:         pos_[set_] = MorphStep(pos_[set_], dir); break;
    }
    back_[set_] = 0;                         // a turn forgets what a Y could bring back
    params_.bypass = false;
    Apply();
  }
  // Y: a short press snaps the set showing to clean, again brings it back. Hold Y: every set
  // that is not clean snaps to clean; when all are clean, it brings back what it cleared.
  // Works when locked too; echoes already sounding ring out.
  FLASHMEM void MorphClear(bool all) {
    bool any = false;
    for (int i = 0; i < kSets; ++i) if ((all || i == set_) && pos_[i]) any = true;
    for (int i = 0; i < kSets; ++i) {
      if (!all && i != set_) continue;
      if (any) { if (pos_[i]) { back_[i] = pos_[i]; pos_[i] = 0; } }
      else if (back_[i]) { pos_[i] = back_[i]; back_[i] = 0; }
    }
    params_.bypass = false;
    Apply();
  }
  // CV on the sets (TG FX in the CV settings). u[k] moves set k by u * 200 from its knob position,
  // held to -100..100; bit k of `on` says an input steers set k. Morph FX follows at once; the other
  // sets take the nearest step (CRUSH and PLATE take every position) and change on the beat (beat =
  // true on the first call of a beat), so a loop or a gate never changes length halfway. Called from
  // the app's Loop().
  FLASHMEM void CvUpdate(const float *u, uint8_t on, bool beat) {
    bool change = false;
    for (int i = 0; i < kSets; ++i) {
      const bool was = (cv_on_ >> i) & 1, is = (on >> i) & 1;
      if (!was && !is) continue;
      if (i != SET_MORPH && !beat) continue;
      int v = pos_[i];
      if (is) {
        const float t = (float)pos_[i] + u[i] * 200.f;
        if (!was || fabsf(t - (float)cv_raw_[i]) > 0.65f) cv_raw_[i] = (int)lroundf(t);   // no flicker on a boundary
        v = ClampI(cv_raw_[i], -100, 100);
        if (i == SET_GLITCH) v = GlitchSnap(v);
        else if (i == SET_CHOP) v = ChopSnap(v);
        else if (i == SET_SPACE) v = SpaceSnap(v);
      }
      if (is != was || v != cv_pos_[i]) change = true;
      cv_pos_[i] = v;
      cv_on_ = (uint8_t)(is ? cv_on_ | (1u << i) : cv_on_ & ~(1u << i));
    }
    if (change) Apply();
  }
  bool cv_moves() const { return (cv_on_ >> set_) & 1; }   // CV steers the set showing
  int set_knob(int i) const { return pos_[i]; }           // set i: the knob position, and what plays
  int set_pos(int i) const { return Pos(i); }
  FLASHMEM void MorphSwitch() { set_ = (set_ + 1) % kSets; }  // shows the next set; no sound change
  FLASHMEM void MorphLock() { locked_[set_] = !locked_[set_]; }   // stops the knob only
  FLASHMEM void MorphRandom(uint32_t seed) {      // Chop: new JUMP dice; Space: a new room
    if (set_ == SET_GLITCH) grit_ = RandomGrit(seed);
    else if (set_ == SET_CHOP) chop_.seed = seed * 2654435761u + 11u;
    else if (set_ == SET_SPACE) room_ = RandomRoom(seed);
    else flavour_ = RandomFlavour(seed);
    random_[set_] = true;
    Apply();
  }
  FLASHMEM void MorphPlain() {
    if (set_ == SET_GLITCH) grit_ = Grit();
    else if (set_ == SET_CHOP) chop_ = ChopStyle();
    else if (set_ == SET_SPACE) room_ = Room();
    else flavour_ = Flavour();
    random_[set_] = false;
    Apply();
  }
  int morph_set() const { return set_; }
  int morph() const { return Pos(set_); }                                  // what plays, CV included
  int morph_other(int k) const { return Pos((set_ + 1 + k) % kSets); }   // k = 0 .. kSets - 2: the next sets
  bool locked() const { return locked_[set_]; }
  bool random_on() const { return random_[set_]; }
  FLASHMEM const char *MorphName() const {
    static const char *const kNames[kSets] = { "Morph FX", "Glitch FX", "Chop FX", "Space FX" };
    return kNames[set_];
  }
  // The bottom row's value on PLAY: CLEAN, DARK 40%, R1/2 88%, PONG 1/8, PONG /4, JUMP 16-8,
  // PLATE 40%, GATE 1/8 (NO MEM: no reverb without PSRAM) ...
  // STUTTER and PING-PONG name the length the loop really plays: a note longer than the memory (no
  // PSRAM, or a bar below 120 BPM) is halved, and so is the name. JUMP names its band by the notes'
  // numbers: JUMP 16-8 = 1/16 to 1/8, JUMP 2-1 = 1/2 to 1 bar.
  FLASHMEM void MorphValue(char *out, int size) const {
    const int m = Pos(set_), a = m < 0 ? -m : m;
    if (m == 0) { snprintf(out, size, "CLEAN"); return; }
    if (set_ == SET_SPACE) {
      AudioFx *f = OC::AudioIO::Fx();
      if (f && !f->has_reverb()) snprintf(out, size, "NO MEM");
      else if (m < 0) snprintf(out, size, "PLATE %d%%", a);
      else snprintf(out, size, "GATE %s", kGateNames[SpaceZone(m)]);
      return;
    }
    if (set_ == SET_MORPH) { snprintf(out, size, "%s %d%%", m < 0 ? "DARK" : "LIFT", a); return; }
    if (set_ == SET_GLITCH) {
      if (m < 0) { snprintf(out, size, "CRUSH %d%%", a); return; }
      const int z = StutterZone(m);
      snprintf(out, size, "%s%s%s %d%%", z > kStutterSteps / 2 ? "R" : "",
               NoteName(StutterBeats(z), grit_.triplet), grit_.triplet ? "T" : "", m);
      return;
    }
    const int z = ChopZone(m);
    if (m > 0) {
      if (z >= kJumpSteps) { snprintf(out, size, "JUMP ANY"); return; }
      snprintf(out, size, "JUMP %s-%s", Den(NoteName(JumpLo(z) * 0.125f, false)), Den(NoteName(JumpHi(z) * 0.125f, false)));
      return;
    }
    if (Pos(SET_GLITCH) > 0) { snprintf(out, size, "PONG /%d", PongTurn(z)); return; }   // turns STUTTER's loop round
    snprintf(out, size, "PONG %s", NoteName(PongUnits(z) * 0.125f, false));   // 1BAR .. 1/16
  }

  // ---- called every app tick ----
  void Tick(bool throwing, bool repeating, float beat_s) {
    throwing_ = throwing;
    repeating_ = repeating;
    beat_s_ = beat_s;
    if (AudioFx *f = OC::AudioIO::Fx()) f->SetLive(throwing, repeating, beat_s);
  }

  // ---- called from the app's Loop() ----
  void Poll() {
    AudioFx *f = OC::AudioIO::Fx();
    const uint32_t now = millis();
    if (!f || now - meter_ms_ < 40) return;
    meter_ms_ = now;
    const float in = f->core.in_peak, out = f->core.out_peak;
    f->core.ClearMeters();
    in_show_ = in > in_show_ * 0.85f ? in : in_show_ * 0.85f;      // fast up, slow down
    out_show_ = out > out_show_ * 0.85f ? out : out_show_ * 0.85f;
    if (f->core.clipped) { f->core.clipped = false; clip_show_ = true; clip_ms_ = now; }
    else if (clip_show_ && now - clip_ms_ > 1000) clip_show_ = false;
  }

  // ---- controls ----
  // Left scrolls, left press selects; the right knob only changes a selected setting.
  FLASHMEM void TurnLeft(int dir) {         // scroll; scrolling always lets go of the setting
    selected_ = false;
    cursor_ = ClampI(cursor_ + (dir > 0 ? 1 : -1), 0, ITEM_COUNT - 1);
    if (cursor_ < top_) top_ = cursor_;
    if (cursor_ >= top_ + kRows) top_ = cursor_ - kRows + 1;
  }
  FLASHMEM void TurnRight(int dir) {        // change the selected setting
    if (!selected_) return;
    const int step = dir > 0 ? 1 : -1;
    switch (cursor_) {
      case ITEM_FILTER:   params_.filter += dir; break;
      case ITEM_RESO:     params_.reso += dir; break;
      case ITEM_ECHO:     params_.echo_div += step; break;
      case ITEM_FEEDBACK: params_.feedback += dir; break;
      case ITEM_SEND:     params_.send += dir; break;
      case ITEM_ECHOLVL:  params_.echo_level += dir; break;
      case ITEM_RV_MIX:   params_.rv_mix += dir; break;
      case ITEM_RV_SIZE:  params_.rv_size += dir; break;
      case ITEM_RV_DECAY: params_.rv_decay += dir; break;
      case ITEM_RV_TONE:  params_.rv_tone += dir; break;
      case ITEM_RV_PRE:   params_.rv_pre += step; break;
      case ITEM_RV_GATE:  params_.rv_gate += step; break;
      case ITEM_REPEAT:   params_.repeat_div += step; break;
      case ITEM_REVERSE:  params_.reverse = dir > 0; break;
      case ITEM_LEVEL:    params_.level += dir; break;
      case ITEM_INPUT:    params_.mono = dir > 0; break;
      case ITEM_KICK:     params_.clean_kick = dir > 0; break;
      default: break;
    }
    Clamp(params_);
    Apply();
  }
  FLASHMEM void PressLeft() { selected_ = !selected_; }   // select, or let go
  FLASHMEM void HoldLeft() {                // hold: this setting back to its default
    const Params d;
    switch (cursor_) {
      case ITEM_FILTER:   params_.filter = d.filter; break;
      case ITEM_RESO:     params_.reso = d.reso; break;
      case ITEM_ECHO:     params_.echo_div = d.echo_div; break;
      case ITEM_FEEDBACK: params_.feedback = d.feedback; break;
      case ITEM_SEND:     params_.send = d.send; break;
      case ITEM_ECHOLVL:  params_.echo_level = d.echo_level; break;
      case ITEM_RV_MIX:   params_.rv_mix = d.rv_mix; break;
      case ITEM_RV_SIZE:  params_.rv_size = d.rv_size; break;
      case ITEM_RV_DECAY: params_.rv_decay = d.rv_decay; break;
      case ITEM_RV_TONE:  params_.rv_tone = d.rv_tone; break;
      case ITEM_RV_PRE:   params_.rv_pre = d.rv_pre; break;
      case ITEM_RV_GATE:  params_.rv_gate = d.rv_gate; break;
      case ITEM_REPEAT:   params_.repeat_div = d.repeat_div; break;
      case ITEM_REVERSE:  params_.reverse = d.reverse; break;
      case ITEM_LEVEL:    params_.level = d.level; break;
      case ITEM_INPUT:    params_.mono = d.mono; break;
      case ITEM_KICK:     params_.clean_kick = d.clean_kick; break;
      default: break;
    }
    Apply();
  }
  FLASHMEM void PressRight() {              // compare with the dry signal
    params_.bypass = !params_.bypass;
    Apply();
  }

  // ---- screen ----
  // Shown in place of the app name; 8 characters at most.
  FLASHMEM const char *Title() const {
    AudioFx *f = OC::AudioIO::Fx();
    if (f && !f->has_memory()) return "NO MEM";
    if (repeating_) return "REPEAT";
    if (throwing_) return "THROW";
    if (params_.bypass) return "DRY";
    if (Pos(SET_GLITCH)) return "GLITCH";
    if (Pos(SET_CHOP)) return "CHOP";
    if (Pos(SET_SPACE)) return "SPACE";
    return Pos(SET_MORPH) ? "MORPH" : "FX";
  }

  // Everything below the header.
  FLASHMEM void Draw() const {
    static const char *const kNames[ITEM_COUNT] = {
      "Filter", "Reso", "Echo time", "Feedback", "Send", "Echo vol",
      "Rev mix", "Rev size", "Rev decay", "Rev tone", "Pre-delay", "Rev gate",
      "Repeat", "Reverse", "Level", "Input", "Clean kick" };
    static const char *const kEchoNames[kEchoDivs] = { "1/16", "1/8", "1/8.", "1/4" };
    static const char *const kPreNames[kPreDivs] = { "OFF", "1/64", "1/32", "1/16" };
    static const char *const kRepeatNames[kRepeatDivs] = { "1/16", "1/8", "1/4" };
    for (int row = 0; row < kRows; ++row) {
      const int i = top_ + row;
      const int y = 13 + row * 9;
      graphics.setPrintPos(4, y);
      graphics.print(kNames[i]);
      graphics.setPrintPos(72, y);
      switch (i) {
        case ITEM_FILTER:
          if (params_.filter == 0) graphics.print("OFF");
          else graphics.printf("%s %d", params_.filter < 0 ? "LP" : "HP", abs(params_.filter));
          break;
        case ITEM_RESO:     graphics.printf("%d%%", params_.reso); break;
        case ITEM_ECHO:     graphics.print(kEchoNames[params_.echo_div]); break;
        case ITEM_FEEDBACK: graphics.printf("%d%%", params_.feedback); break;
        case ITEM_SEND:     graphics.printf("%d%%", params_.send); break;
        case ITEM_ECHOLVL:  graphics.printf("%d%%", params_.echo_level); break;
        case ITEM_RV_MIX:   graphics.printf("%d%%", params_.rv_mix); break;
        case ITEM_RV_SIZE:  graphics.printf("%d%%", params_.rv_size); break;
        case ITEM_RV_DECAY: graphics.printf("%d%%", params_.rv_decay); break;
        case ITEM_RV_TONE:  graphics.printf("%d%%", params_.rv_tone); break;
        case ITEM_RV_PRE:   graphics.print(kPreNames[params_.rv_pre]); break;
        case ITEM_RV_GATE:  graphics.print(kGateNames[params_.rv_gate]); break;
        case ITEM_REPEAT:   graphics.print(kRepeatNames[params_.repeat_div]); break;
        case ITEM_REVERSE:  graphics.print(params_.reverse ? "ON" : "OFF"); break;
        case ITEM_LEVEL:    graphics.printf("%d%%", params_.level); break;
        case ITEM_INPUT:    graphics.print(params_.mono ? "MONO L" : "STEREO"); break;
        case ITEM_KICK:     graphics.print(params_.clean_kick ? "ON" : "OFF"); break;
      }
      if (i == cursor_) {                   // framed = browsing, inverted = right knob adjusts
        if (selected_) graphics.invertRect(1, y - 1, 126, 9);
        else graphics.drawFrame(1, y - 1, 126, 9);
      }
    }
    // both meters on one line, so there is a clear gap under the list
    graphics.setPrintPos(1, 55); graphics.print("IN");
    graphics.setPrintPos(66, 55); graphics.print(clip_show_ ? "CLP" : "OUT");
    graphics.drawRect(16, 56, BarWidth(in_show_, 44), 6);
    graphics.drawRect(87, 56, BarWidth(out_show_, 40), 6);
  }

private:
  int Pos(int i) const { return ((cv_on_ >> i) & 1) ? cv_pos_[i] : pos_[i]; }   // what set i plays
  FLASHMEM void Apply() const {
    if (AudioFx *f = OC::AudioIO::Fx())
      f->SetParams(Space(Chop(Glitch(Morph(params_, Pos(SET_MORPH), flavour_), Pos(SET_GLITCH), grit_), Pos(SET_CHOP), chop_),
                         Pos(SET_SPACE), room_));
  }
  static constexpr const char *kGateNames[kGateDivs] = { "OFF", "1/16", "1/8", "1/4", "1/2", "1BAR" };
  // "1/16" -> "16", "1BAR" -> "1": a JUMP band's note numbers
  static const char *Den(const char *name) { return name[1] == '/' ? name + 2 : "1"; }
  // The note a loop of `beats` really plays at today's tempo and memory: 1BAR, 1/2 .. 1/32.
  FLASHMEM const char *NoteName(float beats, bool triplet) const {
    static const char *const kNames[6] = { "1BAR", "1/2", "1/4", "1/8", "1/16", "1/32" };
    AudioFx *f = OC::AudioIO::Fx();
    if (f && f->has_memory()) {
      const float sr = f->core.sample_rate(), b = beat_s_ * beats * (triplet ? 2.f / 3.f : 1.f);
      const float want = b * sr;
      for (float n = (float)FitSamples(b, sr, f->core.rep_frames()); n < want * 0.75f && beats > 0.125f; n *= 2.f)
        beats *= 0.5f;                       // halved to fit: name the length it plays
    }
    int k = 0;
    for (float v = 4.f; k < 5 && beats < v * 0.75f; v *= 0.5f) ++k;
    return kNames[k];
  }
  // -48 dB..0 dB across the bar, so quiet signals still show
  static int BarWidth(float peak, int full) {
    if (peak <= 0.004f) return 0;
    const float db = 20.f * log10f(peak);
    const int w = (int)((db + 48.f) * full / 48.f);
    return w < 0 ? 0 : (w > full ? full : w);
  }

  Params params_;
  int cursor_ = ITEM_FILTER, top_ = 0;
  float in_show_ = 0.f, out_show_ = 0.f;
  uint32_t meter_ms_ = 0, clip_ms_ = 0;
  bool clip_show_ = false;
  int set_ = 0, pos_[kSets] = {}, back_[kSets] = {};
  int cv_pos_[kSets] = {}, cv_raw_[kSets] = {};   // CV: the position it gives, before the steps
  uint8_t cv_on_ = 0;
  bool locked_[kSets] = {}, random_[kSets] = {}, selected_ = false;
  Flavour flavour_;
  Grit grit_;
  ChopStyle chop_;
  Room room_;
  float beat_s_ = 0.5f;
  volatile bool throwing_ = false, repeating_ = false;
};

} // namespace fx
