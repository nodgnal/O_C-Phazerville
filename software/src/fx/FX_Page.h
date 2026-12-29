// Freakout FX as a page of Jan's Freakout. The sequencer keeps running, and the echo
// and repeat follow its tempo. Everything about the page is here; JansFreakout.h only
// has short hooks into it (search for JF_FX). Morph FX, Glitch FX and Chop FX, played from
// Jan's PLAY page, live here too.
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
    ITEM_REPEAT, ITEM_REVERSE, ITEM_LEVEL, ITEM_INPUT, ITEM_COUNT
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
  // Three sets that stack, each one position -100..+100 with 0 = clean: MORPH (DARK / LIFT),
  // GLITCH (CRUSH / STUTTER) and CHOP (PING-PONG / JUMP, v8.2). Holding the left knob steps
  // through them; the controls work on the set showing.
  static constexpr int kSets = 3;
  enum Set : int8_t { SET_MORPH, SET_GLITCH, SET_CHOP };
  FLASHMEM void MorphTurn(int dir) {
    if (locked_[set_]) return;
    pos_[set_] = set_ == SET_GLITCH ? GlitchStep(pos_[set_], dir)
               : (set_ == SET_CHOP ? ChopStep(pos_[set_], dir) : MorphStep(pos_[set_], dir));
    for (int i = 0; i < kSets; ++i) back_[i] = 0;
    params_.bypass = false;
    Apply();
  }
  // Y: snap every set to clean; again: jump back to where they were. Works when locked too.
  // Echoes already sounding ring out.
  FLASHMEM void MorphDrop() {
    bool drop = false, back = false;
    for (int i = 0; i < kSets; ++i) { drop = drop || pos_[i]; back = back || back_[i]; }
    if (!drop && !back) return;
    for (int i = 0; i < kSets; ++i) {
      if (drop) { back_[i] = pos_[i]; pos_[i] = 0; }
      else { pos_[i] = back_[i]; back_[i] = 0; }
    }
    params_.bypass = false;
    Apply();
  }
  FLASHMEM void MorphSwitch() { set_ = (set_ + 1) % kSets; }  // shows the next set; no sound change
  FLASHMEM void MorphLock() { locked_[set_] = !locked_[set_]; }   // stops the knob only
  FLASHMEM void MorphRandom(uint32_t seed) {      // Chop: new JUMP dice
    if (set_ == SET_GLITCH) grit_ = RandomGrit(seed);
    else if (set_ == SET_CHOP) chop_.seed = seed * 2654435761u + 11u;
    else flavour_ = RandomFlavour(seed);
    random_[set_] = true;
    Apply();
  }
  FLASHMEM void MorphPlain() {
    if (set_ == SET_GLITCH) grit_ = Grit();
    else if (set_ == SET_CHOP) chop_ = ChopStyle();
    else flavour_ = Flavour();
    random_[set_] = false;
    Apply();
  }
  int morph_set() const { return set_; }
  int morph() const { return pos_[set_]; }
  int morph_other(int k) const { return pos_[(set_ + 1 + k) % kSets]; }   // k = 0, 1: the next two sets
  bool locked() const { return locked_[set_]; }
  bool random_on() const { return random_[set_]; }
  FLASHMEM const char *MorphName() const {
    return set_ == SET_GLITCH ? "Glitch FX" : (set_ == SET_CHOP ? "Chop FX" : "Morph FX");
  }
  // The bottom row's value on PLAY: CLEAN, DARK 40%, R1/2 88%, PONG 1/8, JUMP 50% ... STUTTER and
  // PING-PONG name the length the loop really plays: a note longer than the memory (no PSRAM, or a
  // bar below 120 BPM) is halved, and so is the name (v8.2).
  FLASHMEM void MorphValue(char *out, int size) const {
    const int m = pos_[set_], a = m < 0 ? -m : m;
    if (m == 0) { snprintf(out, size, "CLEAN"); return; }
    if (set_ == SET_MORPH) { snprintf(out, size, "%s %d%%", m < 0 ? "DARK" : "LIFT", a); return; }
    if (set_ == SET_GLITCH) {
      if (m < 0) { snprintf(out, size, "CRUSH %d%%", a); return; }
      const int z = StutterZone(m);
      snprintf(out, size, "%s%s%s %d%%", z > kStutterSteps / 2 ? "R" : "",
               NoteName(StutterBeats(z), grit_.triplet), grit_.triplet ? "T" : "", m);
      return;
    }
    if (m > 0) { snprintf(out, size, "JUMP %d%%", m); return; }
    if (pos_[SET_GLITCH] > 0) { snprintf(out, size, "PONG ON"); return; }   // turns STUTTER's loop round
    snprintf(out, size, "PONG %s", NoteName((16 >> ChopZone(m)) * 0.125f, false));   // 1/4 .. 1/32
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
      case ITEM_REPEAT:   params_.repeat_div += step; break;
      case ITEM_REVERSE:  params_.reverse = dir > 0; break;
      case ITEM_LEVEL:    params_.level += dir; break;
      case ITEM_INPUT:    params_.mono = dir > 0; break;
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
      case ITEM_REPEAT:   params_.repeat_div = d.repeat_div; break;
      case ITEM_REVERSE:  params_.reverse = d.reverse; break;
      case ITEM_LEVEL:    params_.level = d.level; break;
      case ITEM_INPUT:    params_.mono = d.mono; break;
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
    return pos_[SET_GLITCH] ? "GLITCH" : (pos_[SET_CHOP] ? "CHOP" : (pos_[SET_MORPH] ? "MORPH" : "FX"));
  }

  // Everything below the header.
  FLASHMEM void Draw() const {
    static const char *const kNames[ITEM_COUNT] = {
      "Filter", "Reso", "Echo time", "Feedback", "Send", "Echo vol",
      "Repeat", "Reverse", "Level", "Input" };
    static const char *const kEchoNames[kEchoDivs] = { "1/16", "1/8", "1/8.", "1/4" };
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
        case ITEM_REPEAT:   graphics.print(kRepeatNames[params_.repeat_div]); break;
        case ITEM_REVERSE:  graphics.print(params_.reverse ? "ON" : "OFF"); break;
        case ITEM_LEVEL:    graphics.printf("%d%%", params_.level); break;
        case ITEM_INPUT:    graphics.print(params_.mono ? "MONO L" : "STEREO"); break;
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
  void Apply() const {
    if (AudioFx *f = OC::AudioIO::Fx())
      f->SetParams(Chop(Glitch(Morph(params_, pos_[0], flavour_), pos_[1], grit_), pos_[2], chop_));
  }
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
  int set_ = 0, pos_[kSets] = {0, 0, 0}, back_[kSets] = {0, 0, 0};
  bool locked_[kSets] = {false, false, false}, random_[kSets] = {false, false, false}, selected_ = false;
  Flavour flavour_;
  Grit grit_;
  ChopStyle chop_;
  float beat_s_ = 0.5f;
  volatile bool throwing_ = false, repeating_ = false;
};

} // namespace fx
