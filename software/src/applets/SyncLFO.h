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

// SyncLFO: two LFOs that can follow a clock, for Ornament & Crime / Phazerville (Hemisphere).
//
// Digital 1: Clock    Digital 2: Reset (always restarts both LFOs)
// CV 1 / CV 2: assignable (set on the last page, under Dcy)
// Out A: LFO A        Out B: LFO B
//
// Sync mode: rate is "beats per cycle" against the clock (16 beats down to 1/16 of a beat).
// Free mode: rate is the cycle length (16 s down to 8 ms).
// 100% level = +/-3 V. Offset is also +/-100% of 3 V. The total is limited to the output range.
//
// Everything that is not needed while the clock is running (screens, menus, saving) lives in
// flash (FLASHMEM) to save RAM1, the same way the other applets do.

// ---- constant tables (PROGMEM keeps them in flash, not RAM) ----

// Quarter wave of sine, 257 points, 0..32767
static const int16_t kSyncLfoSine[257] PROGMEM = {
  0, 201, 402, 603, 804, 1005, 1206, 1407, 1608, 1809, 2009, 2210,
  2410, 2611, 2811, 3012, 3212, 3412, 3612, 3811, 4011, 4210, 4410, 4609,
  4808, 5007, 5205, 5404, 5602, 5800, 5998, 6195, 6393, 6590, 6786, 6983,
  7179, 7375, 7571, 7767, 7962, 8157, 8351, 8545, 8739, 8933, 9126, 9319,
  9512, 9704, 9896, 10087, 10278, 10469, 10659, 10849, 11039, 11228, 11417, 11605,
  11793, 11980, 12167, 12353, 12539, 12725, 12910, 13094, 13279, 13462, 13645, 13828,
  14010, 14191, 14372, 14553, 14732, 14912, 15090, 15269, 15446, 15623, 15800, 15976,
  16151, 16325, 16499, 16673, 16846, 17018, 17189, 17360, 17530, 17700, 17869, 18037,
  18204, 18371, 18537, 18703, 18868, 19032, 19195, 19357, 19519, 19680, 19841, 20000,
  20159, 20317, 20475, 20631, 20787, 20942, 21096, 21250, 21403, 21554, 21705, 21856,
  22005, 22154, 22301, 22448, 22594, 22739, 22884, 23027, 23170, 23311, 23452, 23592,
  23731, 23870, 24007, 24143, 24279, 24413, 24547, 24680, 24811, 24942, 25072, 25201,
  25329, 25456, 25582, 25708, 25832, 25955, 26077, 26198, 26319, 26438, 26556, 26674,
  26790, 26905, 27019, 27133, 27245, 27356, 27466, 27575, 27683, 27790, 27896, 28001,
  28105, 28208, 28310, 28411, 28510, 28609, 28706, 28803, 28898, 28992, 29085, 29177,
  29268, 29358, 29447, 29534, 29621, 29706, 29791, 29874, 29956, 30037, 30117, 30195,
  30273, 30349, 30424, 30498, 30571, 30643, 30714, 30783, 30852, 30919, 30985, 31050,
  31113, 31176, 31237, 31297, 31356, 31414, 31470, 31526, 31580, 31633, 31685, 31736,
  31785, 31833, 31880, 31926, 31971, 32014, 32057, 32098, 32137, 32176, 32213, 32250,
  32285, 32318, 32351, 32382, 32412, 32441, 32469, 32495, 32521, 32545, 32567, 32589,
  32609, 32628, 32646, 32663, 32678, 32692, 32705, 32717, 32728, 32737, 32745, 32752,
  32757, 32761, 32765, 32766, 32767
};

// 2^(i/12) in 16.16 fixed point, i = 0..12 (used for 1V/oct style rate CV)
static const uint32_t kSyncLfoPow2[13] PROGMEM = {
  65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715, 131072
};

// Attack / decay weights
static const uint8_t kSyncLfoAD[8] PROGMEM = { 1, 2, 3, 4, 6, 8, 12, 16 };

// Sync rates: cycle length in beats = num / den. Index 0 is the slowest.
struct SyncLfoRate { uint8_t num; uint8_t den; };
static const SyncLfoRate kSyncLfoRates[16] PROGMEM = {
  {32, 1}, {16, 1}, {12, 1}, {8, 1}, {6, 1}, {4, 1}, {3, 1}, {2, 1}, {1, 1},
  {1, 2}, {1, 3}, {1, 4}, {1, 6}, {1, 8}, {1, 12}, {1, 16}
};
// Free rates: cycle length in milliseconds. Index 0 is the slowest.
static const uint16_t kSyncLfoFreeMs[12] PROGMEM = {
  16000, 8000, 4000, 2000, 1000, 500, 250, 125, 62, 31, 16, 8
};

class SyncLFO : public HemisphereApplet {
public:
  enum SyncLFOCursor {
    C_WAVE_A, C_RATE_A, C_LEVEL_A, C_OFFSET_A,
    C_WAVE_B, C_RATE_B, C_LEVEL_B, C_OFFSET_B,
    C_PHASE_B, C_MODE,
    C_SCOPE_SEL, C_SCOPE_WAVE, C_SCOPE_ATT, C_SCOPE_DEC,
    C_PROB_A, C_ATTACK_A, C_DECAY_A,
    C_PROB_B, C_ATTACK_B, C_DECAY_B,
    C_CV1, C_CV2,
    MAX_CURSOR = C_CV2
  };

  enum SyncLFOWave { W_SIN, W_TRI, W_UP, W_DOWN, W_SQR, W_SH, W_RND, W_LAST = W_RND };

  enum SyncLFOTarget {
    T_NONE,
    T_RATE_A, T_RATE_B, T_LEVEL_A, T_LEVEL_B, T_OFFSET_A, T_OFFSET_B,
    T_PHASE_B, T_PROB_A, T_PROB_B, T_ATTACK_A, T_ATTACK_B, T_DECAY_A, T_DECAY_B,
    T_LAST = T_DECAY_B
  };

  const char *applet_name() { return "SyncLFO"; }
  const uint8_t *applet_icon() { return PhzIcons::vectorLFO; }

  void Start();
  void View();
  void DrawFullScreen() override;
  void OnEncoderMove(int direction);
  uint64_t OnDataRequest();
  void OnDataReceive(uint64_t data);

  void Controller() {
    // Measure the real gap between clock pulses, whatever the source (jack or internal clock).
    if (since_clock < 4000000u) ++since_clock;
    if (Clock(0)) {
      if (armed_gap) armed_gap = false; // first clock after a reset: the gap since the last one is not a tempo
      else if (since_clock > 8u) {
        // one very long gap = the clock was stopped and restarted: don't take it as the tempo
        if (period_meas != 0 && since_clock > 8u * period_meas && !skipped_gap) skipped_gap = true;
        else { period_meas = since_clock; skipped_gap = false; }
      }
      since_clock = 0;
    }
    const bool rst = Clock(1);
    const bool clk = Clock(0) && !rst; // a clock that arrives with a reset counts as beat 0
    if (rst) {
      Restart(0);
      Restart(1);
      armed = !Clock(0); // reset first, clock after: that clock is beat 0
      armed_gap = armed;
    }

    UpdateEffective();
    const uint32_t period = sync_mode ? SyncPeriod() : 0;
    const uint32_t b_offset = PhaseOffsetB();

    ForEachChannel(ch) {
      if (clk) {
        if (eff_prob[ch] > 0 && int(NextRand() % 100u) < eff_prob[ch]) {
          Restart(ch);
        } else if (sync_mode && eff_rate_cv[ch] == 0) {
          LockToBeat(ch);
        }
      }

      const uint32_t old_phase = phase[ch];
      phase[ch] = old_phase + PhaseIncrement(ch, period);
      if (phase[ch] < old_phase) NewSample(ch);

      const uint32_t eval = phase[ch] + (ch ? b_offset : 0);
      const int w = Shape(wave[ch], eval >> 16, AttackShare(ch), sh_prev[ch], sh_cur[ch]);
      Out(ch, ToCV(ch, w));
    }
    if (clk) armed = false;
  }

protected:
  void SetHelp();

private:
  int cursor = 0;

  // ---- saved settings (64 bits in total, see OnDataRequest) ----
  uint8_t wave[2] = {W_SIN, W_TRI};
  uint8_t rate[2] = {8, 5};      // index into the sync or free table
  uint8_t level_i[2] = {20, 20}; // 0..20 -> -100%..+100% in 10% steps
  uint8_t offset_i[2] = {10, 10};
  uint8_t prob_i[2] = {0, 0};    // 0..5 -> 0%..100% in 20% steps
  uint8_t att_i[2] = {0, 0};     // index into kSyncLfoAD
  uint8_t dec_i[2] = {0, 0};
  uint8_t scope_sel = 0;         // which LFO the scope page edits (0 = A, 1 = B); not saved
  uint8_t phase_i = 0;           // phase offset of B, in 45 degree steps
  bool sync_mode = true;
  uint8_t cv_tgt[2] = {T_NONE, T_NONE};

  // ---- running state ----
  uint32_t phase[2] = {0, 0};
  uint8_t beat_n[2] = {0, 0};
  uint32_t since_clock = 0;  // ticks since the last clock pulse
  bool skipped_gap = false;
  bool armed_gap = false;
  uint32_t period_meas = 0;  // ticks between the last two clock pulses
  bool armed = false; // true between a reset and the next clock
  int16_t sh_prev[2] = {0, 0};
  int16_t sh_cur[2] = {0, 0};
  uint32_t rng = 2463534242u;

  // ---- settings after CV has been applied (recalculated every tick) ----
  int eff_level[2] = {100, 100};
  int eff_offset[2] = {0, 0};
  int eff_prob[2] = {0, 0};
  int eff_att16[2] = {16, 16};
  int eff_dec16[2] = {16, 16};
  int eff_rate_cv[2] = {0, 0};
  int eff_phase_cv = 0;

  // ================== engine (runs every tick, so it stays in fast memory) ==================

  static int Clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

  uint32_t NextRand() {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
  }

  int RandQ15() {
    return Clamp(int((NextRand() >> 16) & 0xFFFF) - 32768, -32767, 32767);
  }

  void NewSample(int ch) {
    sh_prev[ch] = sh_cur[ch];
    sh_cur[ch] = RandQ15();
  }

  void Restart(int ch) {
    phase[ch] = 0;
    beat_n[ch] = 0;
    NewSample(ch);
  }

  static SyncLfoRate SyncRateAt(int idx) { return kSyncLfoRates[Clamp(idx, 0, 15)]; }

  uint32_t SyncPeriod() const {
    uint32_t p = period_meas;
    if (p == 0) p = ClockCycleTicks(0);
    if (p == 0) p = 8333; // no clock seen yet: assume 120 BPM
    if (p > 2000000u) p = 2000000u;
    return p;
  }

  // In sync mode the LFO is re-aligned to the beat count on every clock, so it cannot drift.
  void LockToBeat(int ch) {
    const SyncLfoRate r = SyncRateAt(rate[ch]);
    beat_n[ch] = armed ? 0 : (beat_n[ch] + 1) % r.num;
    const uint32_t k = (uint32_t(beat_n[ch]) * r.den) % r.num;
    const uint32_t target = uint32_t((uint64_t(k) << 32) / r.num);
    if (target < phase[ch] && phase[ch] > 0x80000000u) NewSample(ch);
    phase[ch] = target;
  }

  // 2^(cv / one octave) in 16.16 fixed point
  static uint32_t OctaveMultiplier(int cv) {
    const int s = cv >> 7;         // whole semitones (rounds down)
    const int frac = cv & 127;     // 1/128 semitone
    int oct = s / 12;
    int r = s % 12;
    if (r < 0) { r += 12; oct -= 1; }
    const uint32_t a = kSyncLfoPow2[r];
    const uint32_t b = kSyncLfoPow2[r + 1];
    uint32_t m = a + (((b - a) * uint32_t(frac)) >> 7);
    if (oct > 0) m <<= (oct > 8 ? 8 : oct);
    else if (oct < 0) m >>= (-oct > 16 ? 16 : -oct);
    return m;
  }

  uint32_t PhaseIncrement(int ch, uint32_t period) const {
    uint32_t cycle_ticks;
    if (sync_mode) {
      const SyncLfoRate r = SyncRateAt(rate[ch]);
      cycle_ticks = (period * r.num) / r.den;
    } else {
      cycle_ticks = (uint32_t(kSyncLfoFreeMs[Clamp(rate[ch], 0, 11)]) * 16666u) / 1000u;
    }
    if (cycle_ticks < 8) cycle_ticks = 8;
    uint32_t inc = 0xFFFFFFFFu / cycle_ticks;
    if (eff_rate_cv[ch] != 0) {
      const uint64_t scaled = (uint64_t(inc) * OctaveMultiplier(eff_rate_cv[ch])) >> 16;
      inc = scaled > 0x40000000u ? 0x40000000u : uint32_t(scaled);
    }
    return inc;
  }

  uint32_t PhaseOffsetB() const {
    const uint32_t steps = uint32_t(phase_i) << 29; // 45 degrees = 1/8 cycle
    const int32_t from_cv = (eff_phase_cv * 65536) / HEMISPHERE_MAX_INPUT_CV; // +/-1 cycle at full CV
    return steps + (uint32_t(from_cv) << 16);
  }

  // Share of the cycle used by the rising half (also the pulse width of the square wave)
  int AttackShare(int ch) const {
    const int a = (eff_att16[ch] * 65536) / (eff_att16[ch] + eff_dec16[ch]);
    return Clamp(a, 1024, 64512);
  }

  int Swing(int v, int range) const { return (v * range) / HEMISPHERE_MAX_INPUT_CV; }

  void UpdateEffective() {
    ForEachChannel(ch) {
      eff_level[ch] = (int(level_i[ch]) - 10) * 10;
      eff_offset[ch] = (int(offset_i[ch]) - 10) * 10;
      eff_prob[ch] = int(prob_i[ch]) * 20;
      eff_att16[ch] = int(kSyncLfoAD[att_i[ch] & 7]) * 16;
      eff_dec16[ch] = int(kSyncLfoAD[dec_i[ch] & 7]) * 16;
      eff_rate_cv[ch] = 0;
    }
    eff_phase_cv = 0;

    ForEachChannel(c) {
      const int t = cv_tgt[c];
      if (t == T_NONE) continue;
      const int v = DetentedIn(c);
      switch (t) {
      case T_RATE_A:   eff_rate_cv[0] += v; break;
      case T_RATE_B:   eff_rate_cv[1] += v; break;
      case T_LEVEL_A:  eff_level[0] = Clamp(eff_level[0] + Swing(v, 100), -100, 100); break;
      case T_LEVEL_B:  eff_level[1] = Clamp(eff_level[1] + Swing(v, 100), -100, 100); break;
      case T_OFFSET_A: eff_offset[0] = Clamp(eff_offset[0] + Swing(v, 100), -100, 100); break;
      case T_OFFSET_B: eff_offset[1] = Clamp(eff_offset[1] + Swing(v, 100), -100, 100); break;
      case T_PHASE_B:  eff_phase_cv += v; break;
      case T_PROB_A:   eff_prob[0] = Clamp(eff_prob[0] + Swing(v, 100), 0, 100); break;
      case T_PROB_B:   eff_prob[1] = Clamp(eff_prob[1] + Swing(v, 100), 0, 100); break;
      case T_ATTACK_A: eff_att16[0] = Clamp(eff_att16[0] + Swing(v, 256), 16, 256); break;
      case T_ATTACK_B: eff_att16[1] = Clamp(eff_att16[1] + Swing(v, 256), 16, 256); break;
      case T_DECAY_A:  eff_dec16[0] = Clamp(eff_dec16[0] + Swing(v, 256), 16, 256); break;
      case T_DECAY_B:  eff_dec16[1] = Clamp(eff_dec16[1] + Swing(v, 256), 16, 256); break;
      }
    }
  }

  // sine of a 16-bit phase, -32767..32767
  static int SineQ15(uint32_t ph16) {
    const uint32_t quadrant = (ph16 >> 14) & 3;
    const int i = (ph16 >> 6) & 0xFF;
    const int frac = ph16 & 0x3F;
    int a, b;
    if (quadrant & 1) {
      a = kSyncLfoSine[256 - i];
      b = kSyncLfoSine[255 - i];
    } else {
      a = kSyncLfoSine[i];
      b = kSyncLfoSine[i + 1];
    }
    int v = a + (((b - a) * frac) >> 6);
    return (quadrant & 2) ? -v : v;
  }

  // One point of a wave. p16 = position in the cycle (0..65535), a16 = attack share (Q16).
  // Every wave starts at its lowest point; the first part of the cycle (attack) rises, the rest falls.
  static int Shape(int wave_type, int p16, int a16, int prev, int cur) {
    p16 &= 0xFFFF;
    int q16; // position after splitting the cycle into attack and decay halves
    if (p16 < a16) q16 = int((uint32_t(p16) * 32768u) / uint32_t(a16));
    else q16 = 32768 + int((uint32_t(p16 - a16) * 32768u) / uint32_t(65536 - a16));

    switch (wave_type) {
    case W_SIN: return SineQ15(uint32_t(q16 + 49152)); // -cos
    case W_TRI:
      if (q16 < 32768) return Clamp(-32767 + q16 * 2, -32767, 32767);
      return Clamp(32767 - (q16 - 32768) * 2, -32767, 32767);
    case W_UP:   return Clamp(p16 - 32768, -32767, 32767);
    case W_DOWN: return Clamp(32767 - p16, -32767, 32767);
    case W_SQR:  return p16 < a16 ? 32767 : -32767;
    case W_SH:   return cur;
    case W_RND:  return prev + int((int64_t(cur - prev) * (p16 >> 1)) >> 15);
    }
    return 0;
  }

  // level and offset applied to a wave point -> -32767..32767
  int Total(int ch, int w) const {
    const int t = (w * eff_level[ch]) / 100 + (eff_offset[ch] * 32767) / 100;
    return Clamp(t, -65534, 65534);
  }

  int ToCV(int ch, int w) const {
    const int cv = (Total(ch, w) * HEMISPHERE_3V_CV) / 32767;
    return Clamp(cv, HEMISPHERE_MIN_CV, HEMISPHERE_MAX_CV);
  }

  // ================== screens (flash) ==================
  void DrawPage1() const;
  void DrawPage2() const;
  void DrawPageScope() const;
  void DrawScope(int y_top, int y_bot, int solid) const;
  void DrawScopeAt(int x0, int w, int y_top, int y_bot, int solid) const;
  int ScopeY(int ch, int x, int w, int mid, int half, uint32_t b_offset) const;
  const char *RateLabel(int ch) const;
};

// ===================== everything below lives in flash =====================

static const char *const kSyncLfoWaveNames[7] = {"Sin", "Tri", "Up", "Dn", "Sqr", "S&H", "Rnd"};
// Two letter names for the scope page row (attack and decay can be two digits, so space is tight)
static const char *const kSyncLfoWaveShort[7] = {"Si", "Tr", "Up", "Dn", "Sq", "SH", "Rn"};
static const char *const kSyncLfoSyncLabels[16] = {
  "32", "16", "12", "8", "6", "4", "3", "2", "1", "1/2", "1/3", "1/4", "1/6", "1/8", "1/12", "1/16"
};
static const char *const kSyncLfoFreeLabels[12] = {
  "16s", "8s", "4s", "2s", "1s", "500m", "250m", "125m", "62m", "31m", "16m", "8m"
};
static const char *const kSyncLfoTargetNames[14] = {
  "None", "Rate A", "Rate B", "Lvl A", "Lvl B", "Off A", "Off B",
  "Phase B", "Prob A", "Prob B", "Atk A", "Atk B", "Dcy A", "Dcy B"
};
static const char *const kSyncLfoCursorNames[22] = {
  "Wave A", "Rate A", "Level A", "Offset A",
  "Wave B", "Rate B", "Level B", "Offset B",
  "Phase B", "Mode",
  "LFO", "Wave", "Attack", "Decay",
  "Retrig A", "Attack A", "Decay A",
  "Retrig B", "Attack B", "Decay B",
  "CV1 To", "CV2 To"
};

FLASHMEM void SyncLFO::Start() {
  rng = micros() | 1u;
  Restart(0);
  Restart(1);
  UpdateEffective();
}

FLASHMEM void SyncLFO::SetHelp() {
  //                    "-------" <-- Label size guide
  help[HELP_DIGITAL1] = "Clock";
  help[HELP_DIGITAL2] = "Reset";
  help[HELP_CV1]      = kSyncLfoTargetNames[cv_tgt[0]];
  help[HELP_CV2]      = kSyncLfoTargetNames[cv_tgt[1]];
  help[HELP_OUT1]     = "LFO A";
  help[HELP_OUT2]     = "LFO B";
  help[HELP_EXTRA1]   = "Enc: Select/Edit";
  help[HELP_EXTRA2]   = "     Parameters";
}

FLASHMEM void SyncLFO::OnEncoderMove(int direction) {
  if (!EditMode()) {
    MoveCursor(cursor, direction, MAX_CURSOR);
    return;
  }

  switch (cursor) {
  case C_WAVE_A: wave[0] = Clamp(wave[0] + direction, 0, W_LAST); break;
  case C_WAVE_B: wave[1] = Clamp(wave[1] + direction, 0, W_LAST); break;
  case C_SCOPE_SEL: scope_sel = direction > 0 ? 1 : 0; break;
  case C_SCOPE_WAVE: wave[scope_sel] = Clamp(wave[scope_sel] + direction, 0, W_LAST); break;
  case C_SCOPE_ATT: att_i[scope_sel] = Clamp(att_i[scope_sel] + direction, 0, 7); break;
  case C_SCOPE_DEC: dec_i[scope_sel] = Clamp(dec_i[scope_sel] + direction, 0, 7); break;
  case C_RATE_A: rate[0] = Clamp(rate[0] + direction, 0, sync_mode ? 15 : 11); break;
  case C_RATE_B: rate[1] = Clamp(rate[1] + direction, 0, sync_mode ? 15 : 11); break;
  case C_LEVEL_A: level_i[0] = Clamp(level_i[0] + direction, 0, 20); break;
  case C_LEVEL_B: level_i[1] = Clamp(level_i[1] + direction, 0, 20); break;
  case C_OFFSET_A: offset_i[0] = Clamp(offset_i[0] + direction, 0, 20); break;
  case C_OFFSET_B: offset_i[1] = Clamp(offset_i[1] + direction, 0, 20); break;
  case C_PHASE_B: phase_i = (phase_i + direction + 8) & 7; break;
  case C_MODE:
    sync_mode = !sync_mode;
    if (!sync_mode) {
      rate[0] = Clamp(rate[0], 0, 11);
      rate[1] = Clamp(rate[1], 0, 11);
    }
    break;
  case C_PROB_A: prob_i[0] = Clamp(prob_i[0] + direction, 0, 5); break;
  case C_PROB_B: prob_i[1] = Clamp(prob_i[1] + direction, 0, 5); break;
  case C_ATTACK_A: att_i[0] = Clamp(att_i[0] + direction, 0, 7); break;
  case C_ATTACK_B: att_i[1] = Clamp(att_i[1] + direction, 0, 7); break;
  case C_DECAY_A: dec_i[0] = Clamp(dec_i[0] + direction, 0, 7); break;
  case C_DECAY_B: dec_i[1] = Clamp(dec_i[1] + direction, 0, 7); break;
  case C_CV1: cv_tgt[0] = Clamp(cv_tgt[0] + direction, 0, T_LAST); break;
  case C_CV2: cv_tgt[1] = Clamp(cv_tgt[1] + direction, 0, T_LAST); break;
  }
}

// 64 bits: A uses bits 0-25, B uses bits 26-51, then mode, phase, CV targets.
FLASHMEM uint64_t SyncLFO::OnDataRequest() {
  uint64_t data = 0;
  for (int ch = 0; ch < 2; ++ch) {
    const int base = ch * 26;
    Pack(data, PackLocation{size_t(base + 0), 3}, wave[ch]);
    Pack(data, PackLocation{size_t(base + 3), 4}, rate[ch]);
    Pack(data, PackLocation{size_t(base + 7), 5}, level_i[ch]);
    Pack(data, PackLocation{size_t(base + 12), 5}, offset_i[ch]);
    Pack(data, PackLocation{size_t(base + 17), 3}, prob_i[ch]);
    Pack(data, PackLocation{size_t(base + 20), 3}, att_i[ch]);
    Pack(data, PackLocation{size_t(base + 23), 3}, dec_i[ch]);
  }
  Pack(data, PackLocation{52, 1}, sync_mode ? 1 : 0);
  Pack(data, PackLocation{53, 3}, phase_i);
  Pack(data, PackLocation{56, 4}, cv_tgt[0]);
  Pack(data, PackLocation{60, 4}, cv_tgt[1]);
  return data;
}

FLASHMEM void SyncLFO::OnDataReceive(uint64_t data) {
  sync_mode = Unpack(data, PackLocation{52, 1});
  for (int ch = 0; ch < 2; ++ch) {
    const int base = ch * 26;
    wave[ch] = Clamp(Unpack(data, PackLocation{size_t(base + 0), 3}), 0, W_LAST);
    rate[ch] = Clamp(Unpack(data, PackLocation{size_t(base + 3), 4}), 0, sync_mode ? 15 : 11);
    level_i[ch] = Clamp(Unpack(data, PackLocation{size_t(base + 7), 5}), 0, 20);
    offset_i[ch] = Clamp(Unpack(data, PackLocation{size_t(base + 12), 5}), 0, 20);
    prob_i[ch] = Clamp(Unpack(data, PackLocation{size_t(base + 17), 3}), 0, 5);
    att_i[ch] = Unpack(data, PackLocation{size_t(base + 20), 3});
    dec_i[ch] = Unpack(data, PackLocation{size_t(base + 23), 3});
  }
  phase_i = Unpack(data, PackLocation{53, 3});
  cv_tgt[0] = Clamp(Unpack(data, PackLocation{56, 4}), 0, T_LAST);
  cv_tgt[1] = Clamp(Unpack(data, PackLocation{60, 4}), 0, T_LAST);
  Restart(0);
  Restart(1);
}

FLASHMEM const char *SyncLFO::RateLabel(int ch) const {
  return sync_mode ? kSyncLfoSyncLabels[Clamp(rate[ch], 0, 15)]
                   : kSyncLfoFreeLabels[Clamp(rate[ch], 0, 11)];
}

FLASHMEM void SyncLFO::View() {
  if (cursor >= C_SCOPE_SEL && cursor <= C_SCOPE_DEC) { // full-size scope, no title
    DrawPageScope();
    return;
  }
  // No title call here: BaseView already drew it. (Drawing it again overlapped the icon + name that the full-screen view adds.)
  if (cursor < C_SCOPE_SEL) DrawPage1();
  else DrawPage2();
}

// Page 1: wave, rate, level and offset for A and B, plus B phase and the sync/free mode
FLASHMEM void SyncLFO::DrawPage1() const {
  static const int kRowY[4] = {19, 27, 35, 43};
  static const int kColX[2] = {14, 40};
  gfxPrint(kColX[0], 11, "A");
  gfxPrint(kColX[1], 11, "B");
  gfxPrint(0, kRowY[0], "Wv");
  gfxPrint(0, kRowY[1], "Rt");
  gfxPrint(0, kRowY[2], "Lv");
  gfxPrint(0, kRowY[3], "Of");

  for (int ch = 0; ch < 2; ++ch) {
    const int x = kColX[ch];
    gfxPrint(x, kRowY[0], kSyncLfoWaveNames[Clamp(wave[ch], 0, W_LAST)]);
    gfxPrint(x, kRowY[1], RateLabel(ch));
    gfxPrint(x, kRowY[2], (int(level_i[ch]) - 10) * 10);
    gfxPrint(x, kRowY[3], (int(offset_i[ch]) - 10) * 10);
  }
  gfxPrint(0, 52, "Ph");
  gfxPrint(14, 52, int(phase_i) * 45);
  gfxPrint(40, 52, sync_mode ? "SYN" : "FRE");

  const char *label = kSyncLfoCursorNames[cursor];
  switch (cursor) {
  case C_WAVE_A:   gfxCursor(kColX[0], kRowY[0] + 8, 24, label); break;
  case C_RATE_A:   gfxCursor(kColX[0], kRowY[1] + 8, 24, label); break;
  case C_LEVEL_A:  gfxCursor(kColX[0], kRowY[2] + 8, 24, label); break;
  case C_OFFSET_A: gfxCursor(kColX[0], kRowY[3] + 8, 24, label); break;
  case C_WAVE_B:   gfxCursor(kColX[1], kRowY[0] + 8, 24, label); break;
  case C_RATE_B:   gfxCursor(kColX[1], kRowY[1] + 8, 24, label); break;
  case C_LEVEL_B:  gfxCursor(kColX[1], kRowY[2] + 8, 24, label); break;
  case C_OFFSET_B: gfxCursor(kColX[1], kRowY[3] + 8, 24, label); break;
  case C_PHASE_B:  gfxCursor(14, 60, 20, label); break;
  case C_MODE:     gfxCursor(40, 60, 18, label); break;
  }
}

// Page 2: retrigger probability, attack and decay for A and B, then what CV 1 and CV 2 control.
// (The full-size scope page covers the scope, so there is no small one here.)
FLASHMEM void SyncLFO::DrawPage2() const {
  static const int kRowY[5] = {19, 27, 35, 43, 51};
  static const int kColX[2] = {14, 40};
  gfxPrint(kColX[0], 11, "A");
  gfxPrint(kColX[1], 11, "B");
  gfxPrint(0, kRowY[0], "Rg");
  gfxPrint(0, kRowY[1], "At");
  gfxPrint(0, kRowY[2], "Dc");
  gfxPrint(0, kRowY[3], "C1");
  gfxPrint(0, kRowY[4], "C2");

  for (int ch = 0; ch < 2; ++ch) {
    const int x = kColX[ch];
    gfxPrint(x, kRowY[0], int(prob_i[ch]) * 20);
    gfxPrint(x, kRowY[1], int(kSyncLfoAD[att_i[ch] & 7]));
    gfxPrint(x, kRowY[2], int(kSyncLfoAD[dec_i[ch] & 7]));
  }
  gfxPrint(14, kRowY[3], kSyncLfoTargetNames[Clamp(cv_tgt[0], 0, T_LAST)]);
  gfxPrint(14, kRowY[4], kSyncLfoTargetNames[Clamp(cv_tgt[1], 0, T_LAST)]);

  const char *label = kSyncLfoCursorNames[cursor];
  switch (cursor) {
  case C_PROB_A:   gfxCursor(kColX[0], kRowY[0] + 8, 24, label); break;
  case C_ATTACK_A: gfxCursor(kColX[0], kRowY[1] + 8, 24, label); break;
  case C_DECAY_A:  gfxCursor(kColX[0], kRowY[2] + 8, 24, label); break;
  case C_PROB_B:   gfxCursor(kColX[1], kRowY[0] + 8, 24, label); break;
  case C_ATTACK_B: gfxCursor(kColX[1], kRowY[1] + 8, 24, label); break;
  case C_DECAY_B:  gfxCursor(kColX[1], kRowY[2] + 8, 24, label); break;
  case C_CV1:      gfxCursor(14, kRowY[3] + 8, 42, label); break;
  case C_CV2:      gfxCursor(14, kRowY[4] + 8, 42, label); break;
  }
}

// Scope page: no title. One row on top: WA/WB picks the LFO, then its wave, attack and decay.
// The picked LFO is drawn as a solid line, the other one dotted.
FLASHMEM void SyncLFO::DrawPageScope() const {
  gfxClear(0, 0, 64, 11); // BaseView already drew the title and its underline: wipe them, this page uses the top row itself
  const int ch = scope_sel & 1;
  const int at = kSyncLfoAD[att_i[ch] & 7];
  const int dc = kSyncLfoAD[dec_i[ch] & 7];
  const int wa_w = (at > 9 ? 3 : 2) * 6 - 1; // ink width of "A3" or "A16"
  const int dc_w = (dc > 9 ? 3 : 2) * 6 - 1;

  gfxPrint(0, 1, "W");
  gfxPrint(6, 1, ch ? "B" : "A");
  gfxPrint(14, 1, kSyncLfoWaveShort[Clamp(wave[ch], 0, W_LAST)]);
  gfxPrint(28, 1, "A");
  gfxPrint(at);
  gfxPrint(46, 1, "D");
  gfxPrint(dc);

  for (int x = 0; x < 64; x += 4) gfxPixel(x, 38); // centre line
  DrawScope(14, 62, ch);

  const char *label = kSyncLfoCursorNames[cursor];
  switch (cursor) {
  case C_SCOPE_SEL:  gfxCursor(0, 9, 11, label); break;
  case C_SCOPE_WAVE: gfxCursor(14, 9, 11, label); break;
  case C_SCOPE_ATT:  gfxCursor(28, 9, wa_w, label); break;
  case C_SCOPE_DEC:  gfxCursor(46, 9, dc_w, label); break;
  }
}

// y position of one LFO at column x of a scope w pixels wide (B is shifted by its phase offset)
FLASHMEM int SyncLFO::ScopeY(int ch, int x, int w, int mid, int half, uint32_t b_offset) const {
  const int p16 = int((uint32_t(x) * 65536u) / uint32_t(w)) + (ch ? int(b_offset >> 16) : 0);
  const int w16 = Shape(wave[ch], p16, AttackShare(ch), sh_prev[ch], sh_cur[ch]);
  return mid - (Clamp(Total(ch, w16), -32767, 32767) * half) / 32767;
}

// One cycle of each LFO. The "solid" one is a line, the other is dotted.
// Small bars show where each one is now.
FLASHMEM void SyncLFO::DrawScope(int y_top, int y_bot, int solid) const {
  DrawScopeAt(gfx_offset, 64, y_top, y_bot, solid);
}

// The same scope at any screen position and width, in absolute screen pixels (x0 includes the hemisphere's offset).
// The half-screen view uses 64 wide; the full-screen view uses 128 wide, or 64 wide in the free half.
FLASHMEM void SyncLFO::DrawScopeAt(int x0, int w, int y_top, int y_bot, int solid) const {
  const int mid = (y_top + y_bot) / 2;
  const int half = (y_bot - y_top) / 2;
  const uint32_t b_offset = PhaseOffsetB();
  const int dotted = 1 - solid;
  int prev_y = mid;

  for (int x = 0; x < w; ++x) {
    const int ys = ScopeY(solid, x, w, mid, half, b_offset);
    if (x > 0) graphics.drawLine(x0 + x - 1, prev_y, x0 + x, ys);
    prev_y = ys;
    if ((x & 1) == 0) graphics.setPixel(x0 + x, ScopeY(dotted, x, w, mid, half, b_offset));
  }

  const int xa = int((uint64_t(phase[0]) * uint32_t(w)) >> 32);
  const int xb = int((uint64_t(uint32_t(phase[1] + b_offset)) * uint32_t(w)) >> 32);
  graphics.drawLine(x0 + xa, y_top - 1, x0 + xa, y_top + 1);
  graphics.drawLine(x0 + xb, y_bot - 1, x0 + xb, y_bot + 1);
}

// Full-screen view. The scope page gets the whole 128 pixels (that is the page you want big).
// Page 1 and the last page keep their layout and put the scope in the free half.
FLASHMEM void SyncLFO::DrawFullScreen() {
  const bool scope_page = cursor >= C_SCOPE_SEL && cursor <= C_SCOPE_DEC;
  if (!scope_page) {
    View();
    DrawScopeAt(64 - gfx_offset, 64, 14, 62, scope_sel & 1);   // the half this applet is not using
    for (int x = 0; x < 64; x += 4) graphics.setPixel(64 - gfx_offset + x, 38);
    return;
  }

  graphics.clearRect(0, 0, 128, 13); // BaseView drew the title on this applet's side: this page uses the whole top row
  const int ch = scope_sel & 1;
  const int at = kSyncLfoAD[att_i[ch] & 7];
  const int dc = kSyncLfoAD[dec_i[ch] & 7];
  const int wa_w = (at > 9 ? 3 : 2) * 6 - 1;
  const int dc_w = (dc > 9 ? 3 : 2) * 6 - 1;
  // The full-screen frame draws its own arrow/clock markers at x 56..72 on the top row, so that strip stays empty:
  // WA/WB and the wave on the left, attack and decay on the right.
  static const int kX[4] = {0, 16, 76, 104};   // WA/WB, wave, attack, decay

  graphics.setPrintPos(kX[0], 1); graphics.print("W"); graphics.print(ch ? "B" : "A");
  graphics.setPrintPos(kX[1], 1); graphics.print(kSyncLfoWaveShort[Clamp(wave[ch], 0, W_LAST)]);
  char buf[8];
  snprintf(buf, sizeof(buf), "A%d", at);
  graphics.setPrintPos(kX[2], 1); graphics.print(buf);
  snprintf(buf, sizeof(buf), "D%d", dc);
  graphics.setPrintPos(kX[3], 1); graphics.print(buf);

  for (int x = 0; x < 128; x += 4) graphics.setPixel(x, 38); // centre line
  DrawScopeAt(0, 128, 14, 62, ch);

  // the cursor, as gfxCursor draws it but without the hemisphere offset
  int cx = 0, cw = 11;
  switch (cursor) {
  case C_SCOPE_SEL:  cx = kX[0]; cw = 11; break;
  case C_SCOPE_WAVE: cx = kX[1]; cw = 11; break;
  case C_SCOPE_ATT:  cx = kX[2]; cw = wa_w; break;
  case C_SCOPE_DEC:  cx = kX[3]; cw = dc_w; break;
  }
  SetLabel(kSyncLfoCursorNames[cursor]);
  SetAux(false);
  if (EditMode()) graphics.invertRect(cx, 9 - 9, cw, 9);
  else if (CursorBlink()) {
    graphics.drawLine(cx, 9, cx + cw - 1, 9);
    graphics.setPixel(cx, 8);
    graphics.setPixel(cx + cw - 1, 8);
  }
}
