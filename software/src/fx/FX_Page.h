// Freakout FX as a page of Jan's Freakout. The sequencer keeps running, and the echo
// and repeat follow its tempo. Everything about the page is here; JansFreakout.h only
// has short hooks into it (search for JF_FX). Morph FX and Glitch FX, played from Jan's
// PLAY page, live here too.
//
// FX is in the audio path whenever Jan's is the current app, clean until played (so a mono
// input is on both outputs from the start). It leaves when the app menu is opened.
#pragma once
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
  FLASHMEM void Enter() {
    if (!used_) {
      OC::AudioIO::OutputStream();          // make sure the audio path exists
      used_ = true;
      Apply();
      OC::AudioIO::SelectFx(true);
    }
  }
  FLASHMEM void Leave() {                   // never leave "dry compare" on behind your back
    selected_ = false;                      // and come back browsing
    params_.bypass = false;
    Apply();
  }
  FLASHMEM void Suspend() {
    selected_ = false;
    if (used_) OC::AudioIO::SelectFx(false);
  }
  FLASHMEM void Resume() {                  // Jan's opened: FX joins the audio path, clean until played
    if (!used_) { Enter(); return; }
    Apply();
    OC::AudioIO::SelectFx(true);
  }

  // ---- Morph FX (played from Jan's PLAY page) ----
  // Two sets that stack, each one position -100..+100 with 0 = clean:
  // MORPH (DARK / LIFT) and GLITCH (CRUSH / STUTTER). The controls work on the set showing.
  static constexpr int kSets = 2;
  FLASHMEM void MorphTurn(int dir) {
    if (locked_[set_]) return;
    Enter();
    pos_[set_] = set_ ? GlitchStep(pos_[set_], dir) : MorphStep(pos_[set_], dir);
    back_[0] = back_[1] = 0;
    params_.bypass = false;
    Apply();
  }
  // Y: snap both sets to clean; again: jump back to where they were. Works when locked too.
  // Echoes already sounding ring out.
  FLASHMEM void MorphDrop() {
    const bool drop = pos_[0] || pos_[1];
    if (!drop && !back_[0] && !back_[1]) return;
    if (!drop) Enter();
    for (int i = 0; i < kSets; ++i) {
      if (drop) { back_[i] = pos_[i]; pos_[i] = 0; }
      else { pos_[i] = back_[i]; back_[i] = 0; }
    }
    params_.bypass = false;
    Apply();
  }
  FLASHMEM void MorphSwitch() { set_ ^= 1; }                  // shows the other set; no sound change
  FLASHMEM void MorphLock() { locked_[set_] = !locked_[set_]; }   // stops the knob only
  FLASHMEM void MorphRandom(uint32_t seed) {
    if (set_) grit_ = RandomGrit(seed); else flavour_ = RandomFlavour(seed);
    random_[set_] = true;
    Apply();
  }
  FLASHMEM void MorphPlain() {
    if (set_) grit_ = Grit(); else flavour_ = Flavour();
    random_[set_] = false;
    Apply();
  }
  int morph_set() const { return set_; }
  int morph() const { return pos_[set_]; }
  int morph_other() const { return pos_[set_ ^ 1]; }
  int stutter_zone() const { return StutterZone(pos_[1]); }
  bool stutter_triplet() const { return grit_.triplet; }
  bool locked() const { return locked_[set_]; }
  bool random_on() const { return random_[set_]; }

  // ---- called every app tick ----
  void Tick(bool throwing, bool repeating, float beat_s) {
    if (!used_) return;
    throwing_ = throwing;
    repeating_ = repeating;
    if (AudioFx *f = OC::AudioIO::Fx()) f->SetLive(throwing, repeating, beat_s);
  }

  // ---- called from the app's Loop() ----
  void Poll() {
    AudioFx *f = OC::AudioIO::Fx();
    const uint32_t now = millis();
    if (!used_ || !f || now - meter_ms_ < 40) return;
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
    return pos_[1] ? "GLITCH" : (pos_[0] ? "MORPH" : "FX");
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
    if (AudioFx *f = OC::AudioIO::Fx()) f->SetParams(Glitch(Morph(params_, pos_[0], flavour_), pos_[1], grit_));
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
  bool clip_show_ = false, used_ = false;
  int set_ = 0, pos_[kSets] = {0, 0}, back_[kSets] = {0, 0};
  bool locked_[kSets] = {false, false}, random_[kSets] = {false, false}, selected_ = false;
  Flavour flavour_;
  Grit grit_;
  volatile bool throwing_ = false, repeating_ = false;
};

} // namespace fx
