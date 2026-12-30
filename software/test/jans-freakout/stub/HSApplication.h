// Host-side stand-in for the parts of the Phazerville API that JansFreakout.h uses.
// Signatures copied from software/src (HSApplication.h, OC_apps.h, HSUtils.h, OC_io.h).
// Purpose: compile the REAL app file on a PC, drive it with fake encoder/button events,
// and render its screen as text. It is not the firmware.
#pragma once
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include <algorithm>
#include "util_stream_buffer.h"

#define FLASHMEM
#define constrain(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))
#define MACRO_CONCAT_(a, b) a##b
#define MACRO_CONCAT(a, b) MACRO_CONCAT_(a, b)
constexpr uint16_t TWOCCS(const char s[3]) { return (uint16_t)(s[0] << 8 | s[1]); }
static constexpr uint32_t OC_CORE_TIMER_RATE = 60;
static constexpr int DAC_CHANNEL_COUNT = 8;
#define HEMISPHERE_MIN_CV (-15360)
#define HEMISPHERE_MAX_CV (15360)

namespace UI {
enum EventType { EVENT_NONE, EVENT_BUTTON_DOWN, EVENT_BUTTON_RELEASE, EVENT_BUTTON_LONG_PRESS,
                 EVENT_BUTTON_LONG_RELEASE, EVENT_ENCODER, EVENT_MISC,
                 EVENT_BUTTON_PRESS = EVENT_BUTTON_RELEASE };   // as src/UI/ui_events.h
struct Event { EventType type; uint16_t control; int value; };
}
namespace OC {
enum AppEvent { APP_EVENT_SUSPEND, APP_EVENT_RESUME, APP_EVENT_SCREENSAVER_ON, APP_EVENT_SCREENSAVER_OFF };
enum OutputMode : uint8_t { OUTPUT_MODE_PITCH, OUTPUT_MODE_GATE, OUTPUT_MODE_UNI, OUTPUT_MODE_RAW };
enum { CONTROL_BUTTON_UP = 1, CONTROL_BUTTON_DOWN = 2, CONTROL_BUTTON_L = 4, CONTROL_BUTTON_R = 8,
       CONTROL_BUTTON_M = 16, CONTROL_BUTTON_UP2 = 32, CONTROL_BUTTON_DOWN2 = 64,
       CONTROL_BUTTON_A = 1, CONTROL_BUTTON_B = 2, CONTROL_BUTTON_X = 32, CONTROL_BUTTON_Y = 64, CONTROL_BUTTON_Z = 16,
       CONTROL_ENCODER_L = 256, CONTROL_ENCODER_R = 512 };
struct InputDesc { char label[33]; void set(const char *l) { strncpy(label, l, 32); } };
struct OutputDesc { char label[33]; OutputMode mode;
  void set(const char *l, OutputMode m) { strncpy(label, l, 32); mode = m; }
  void set_printf(OutputMode m, const char *fmt, ...) { va_list a; va_start(a, fmt); vsnprintf(label, 32, fmt, a); va_end(a); mode = m; } };
struct IOConfig { InputDesc digital_inputs[4]; InputDesc cv[8]; OutputDesc outputs[DAC_CHANNEL_COUNT]; };
struct IOFrame { bool clock[4] = {false, false, false, false}; };
class AppBase {
 public:
  virtual ~AppBase() {}
  virtual void Init() = 0;
  virtual size_t appdata_storage_size() const = 0;
  virtual size_t SaveAppData(util::StreamBufferWriter &) const = 0;
  virtual size_t RestoreAppData(util::StreamBufferReader &) = 0;
  virtual void HandleAppEvent(AppEvent) = 0;
  virtual void Loop() = 0;
  virtual void DrawMenu() const = 0;
  virtual void DrawScreensaver() const = 0;
  virtual void HandleButtonEvent(const UI::Event &) = 0;
  virtual void HandleEncoderEvent(const UI::Event &) = 0;
  virtual void GetIOConfig(IOConfig &) const = 0;
  virtual void DrawDebugInfo() const = 0;
 protected:
  AppBase(uint16_t, const char *const, const char *const) {}
};
template <typename T, typename Traits> class AppBaseImpl : public AppBase {
 protected:
  AppBaseImpl() : AppBase(Traits::id, Traits::app_name, Traits::boring_app_name) {}
};
}
#define OC_APP_CLASS(clazz, app_id, name, boring_name) \
struct MACRO_CONCAT(clazz, Traits) { static constexpr uint16_t id = app_id; \
  static constexpr const char *const app_name = name; static constexpr const char *const boring_app_name = boring_name; }; \
class clazz : public OC::AppBaseImpl<clazz, MACRO_CONCAT(clazz, Traits)>
#define OC_APP_INTERFACE_DECLARE(clazz, s) \
public: \
  clazz() : OC::AppBaseImpl<clazz, MACRO_CONCAT(clazz, Traits)>() { } \
  virtual void Init() final; \
  virtual size_t appdata_storage_size() const final { return kAppDataStorageSize; } \
  virtual size_t SaveAppData(util::StreamBufferWriter &) const final; \
  virtual size_t RestoreAppData(util::StreamBufferReader &) final; \
  virtual void HandleAppEvent(OC::AppEvent) final; \
  virtual void Loop() final; \
  virtual void DrawMenu() const final; \
  virtual void DrawScreensaver() const final; \
  virtual void HandleButtonEvent(const UI::Event &) final; \
  virtual void HandleEncoderEvent(const UI::Event &) final; \
  void Process(OC::IOFrame *ioframe); \
  virtual void GetIOConfig(OC::IOConfig &) const final; \
  virtual void DrawDebugInfo() const final; \
  static constexpr size_t kAppDataStorageSize = s

// ---- screen: 128x64 pixels (+ text recorded by position) ----
struct Screen { char px[64][128]; std::vector<std::string> text; int cx = 0, cy = 0; int bad_chars = 0;
  void clear() { memset(px, ' ', sizeof(px)); text.assign(8, std::string(22, ' ')); } };
inline Screen &screen() { static Screen s; return s; }
inline void gfxPos(int x, int y) { screen().cx = x; screen().cy = y; }
#ifndef PROGMEM
#define PROGMEM
#endif
#include "gfx_font_6x8.h"                              // the firmware's own font (from src/extern/)
// text is recorded by row for the tests AND drawn into pixels with the real 6x8 font
inline void gfxPrint(const char *str) { Screen &s = screen(); int row = s.cy / 8;
  for (const char *c = str; *c; ++c) {
    int col = s.cx / 6; if (row >= 0 && row < 8 && col >= 0 && col < 22) s.text[row][col] = *c;
    if (*c < 32 || *c > 123) ++s.bad_chars;            // the firmware font stops after 'z' (+1 glyph)
    else { const uint8_t *g = ssd1306xled_font6x8 + 6 * (*c - 32);
      for (int i = 0; i < 6; ++i) for (int b = 0; b < 8; ++b) if ((g[i] >> b) & 1) {
        int X = s.cx + i, Y = s.cy + b; if (X >= 0 && X < 128 && Y >= 0 && Y < 64) s.px[Y][X] = '#'; } }
    s.cx += 6; } }
inline void gfxPrint(int num) { char b[16]; snprintf(b, sizeof b, "%d", num); gfxPrint(b); }
inline void gfxPrint(int x, int y, const char *str) { gfxPos(x, y); gfxPrint(str); }
inline void gfxPrint(int x, int y, int num) { gfxPos(x, y); gfxPrint(num); }
inline void gfxPixel(int x, int y) { if (x >= 0 && x < 128 && y >= 0 && y < 64) screen().px[y][x] = '#'; }
inline void gfxRect(int x, int y, int w, int h) { for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) gfxPixel(x + i, y + j); }
inline void gfxLine(int x, int y, int x2, int y2) {     // any direction, like weegfx
  int dx = abs(x2 - x), dy = -abs(y2 - y), sx = x < x2 ? 1 : -1, sy = y < y2 ? 1 : -1, e = dx + dy;
  for (;;) { gfxPixel(x, y); if (x == x2 && y == y2) break; int e2 = 2 * e; if (e2 >= dy) { e += dy; x += sx; } if (e2 <= dx) { e += dx; y += sy; } } }
inline void gfxFrame(int x, int y, int w, int h, bool = false) {
  for (int i = 0; i < w; ++i) { gfxPixel(x + i, y); gfxPixel(x + i, y + h - 1); }
  for (int j = 0; j < h; ++j) { gfxPixel(x, y + j); gfxPixel(x + w - 1, y + j); } }
inline void gfxInvert(int x, int y, int w, int h) { for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) { int X = x + i, Y = y + j;
  if (X >= 0 && X < 128 && Y >= 0 && Y < 64) screen().px[Y][X] = screen().px[Y][X] == '#' ? ' ' : '#'; } }
inline void gfxHeader(const char *str, const uint8_t * = nullptr) { gfxPrint(1, 1, str); gfxLine(0, 10, 127, 10); }


// ---- scales and quantizers (stand-ins for OC_scales.h / HSUtils.h) ----
namespace OC {
namespace Scales { enum { SCALE_USER_COUNT = 4, SCALE_SEMI = 5 }; static constexpr int NUM_SCALES = 60; }
inline const char *const scale_names_short[Scales::NUM_SCALES] = { "USR1","USR2","USR3","USR4","OFF ","SEMI","IONI","DORI","PHRY","LYDI","MIXO","AEOL","LOCR","BLU+","BLU-","PEN+","PEN-","S17","S18","S19","S20","S21","S22","S23","S24","S25","S26","S27","S28","S29","S30","S31","S32","S33","S34","S35","S36","S37","S38","S39","S40","S41","S42","S43","S44","S45","S46","S47","S48","S49","S50","S51","S52","S53","S54","S55","S56","S57","S58","S59" };
}
namespace HS {
inline int mock_scale[8] = {0}, mock_root[8] = {0};
inline int QuantizerLookup(int ch, int note) {        // chromatic, or natural minor for index SEMI+6
  static const int minor[7] = {0, 2, 3, 5, 7, 8, 10};
  int idx = note - 64;
  if (mock_scale[ch] == OC::Scales::SCALE_SEMI + 6) {
    int oct = idx / 7, rel = idx % 7; if (rel < 0) { --oct; rel += 7; }
    return (minor[rel] + 12 * oct) * 128 + (mock_root[ch] << 7);
  }
  return idx * 128 + (mock_root[ch] << 7);
}
inline void QuantizerConfigure(int ch, int scale, uint16_t = 0xffff) { mock_scale[ch] = scale; }
inline int mock_cv[8] = {0};                           // fake CV inputs, raw pitch units
struct MockMIDIState { bool start_q = 0, stop_q = 0; uint8_t clock_count = 0; };   // as HS::MIDIFrame
struct MockFrame { int In(int ch) { return ch < 8 ? mock_cv[ch] : 0; } MockMIDIState MIDIState; };
inline MockFrame frame;
inline int SetRootNote(int ch, int root) { mock_root[ch] = root; return root; }
}

// saving from the app (v8.3 GLOBAL SAVE): counts the saves and remembers whether the app's tick was off
namespace OC {
namespace CORE { inline volatile bool app_isr_enabled = true; }
inline int save_count = 0;
inline bool save_isr_off = false;
inline void save_app_data() { ++save_count; save_isr_off = !CORE::app_isr_enabled; }
}
inline void delay(int) {}

class HSApplication {
 public:
  bool isEditing = false;
  inline bool EditMode() const { return isEditing; }
  void CursorToggle() { isEditing ^= 1; ResetCursor(); }
  void CancelEdit() { isEditing = false; }
  virtual void Start() = 0;
  virtual void Controller() = 0;
  virtual void View() const = 0;
  virtual void Resume() = 0;
  void BaseController(OC::IOFrame *ioframe) { frame_ = ioframe; if (--cursor_countdown < -4000) cursor_countdown = 4000; Controller(); }
  void BaseStart() { cursor_countdown = 4000; Start(); }
  void BaseView() const { View(); }
  void BaseScreensaver(bool = 0) const {}
  void Out(int ch, int value, int = 0) { outputs_[ch] = value; }
  bool Clock(int ch) const { return frame_ && frame_->clock[ch]; }
  bool CursorBlink() const { return cursor_countdown > 0; }
  void ResetCursor() { cursor_countdown = 4000; }
  int outputs_[DAC_CHANNEL_COUNT] = {0};
 private:
  OC::IOFrame *frame_ = nullptr;
  int cursor_countdown = 4000;
};
