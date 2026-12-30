# Freakout FX - effects inside Jan's Freakout

Part of Jan's Freakout since 8.0 (one branch, beta-freakout, from 8.1). Flag ENABLE_APP_FREAKOUT_FX,
on in custom_T41_flags: the T41 and T41_audio images have FX, T41_MTP does not. The FX page is
last in the A/B list (after GLOBAL), so from PLAY one press of A (up) opens it, and one press of
B returns. A short guide for players is docs/nodgnal/JansFreakout-v8.3-FX-quick-start.pdf;
the full description is the Freakout FX chapter of the Jan's manual.

The sequencer keeps running on this page. Echo and repeat follow Jan's tempo (BPM, or the
external clock on trigger 1).

## Controls on the FX page
| Control | Does |
|---|---|
| Left turn | Scroll the list (framed row). Scrolling lets go of a selected setting |
| Left press | Select the row (it inverts); press again to let go |
| Right turn | Change the selected setting. Does nothing while browsing |
| Left hold | Default for the framed or selected setting |
| Right press | Compare with the dry signal (ends when you leave the page) |
| Hold X | Repeat the break (here X does not drop the X lanes) |
| Hold Y | Throw into the echo |
| Z | Run / stop, as everywhere |
| A / B | Previous / next page, as everywhere |

On every Jan's page: gate on trigger 3 = throw, gate on trigger 4 = repeat.

Settings: Filter, Reso, Echo time (1/16, 1/8, dotted 1/8, 1/4), Feedback, Send (0 = throws only),
Echo vol, Repeat (1/16, 1/8, 1/4), Reverse, Level, Input (MONO L by default, or STEREO), Clean kick
(v8.3, OFF by default: ON keeps CRUSH off the lows, under about 150 Hz, so a kick's body stays clean
while the rest crushes).

The header reads FX, DRY, THROW, REPEAT, MORPH, GLITCH or CHOP (those three while that set is off
CLEAN), or NO MEM.

## Morph FX, on Jan's PLAY page
Morph FX is the last setting on the left knob (one click anticlockwise from Seed).

| Control | Does |
|---|---|
| Right turn | Fader, 5 % a click to 40 %, then 2 %: DARK 100 % (darkest) down to CLEAN, then LIFT up to 100 % |
| Left hold | Step through the sets: Morph FX, Glitch FX, Chop FX, then Morph FX again |
| Left press | Lock / unlock the fader (name inverted = locked) |
| Right press | Random: new echo time, resonance, send and feedback for Morph. A * shows |
| Right hold | Back to the standard Morph sound |
| Y press | Snap the set showing to clean; press again to bring it back (works when locked; v8.3) |
| Y hold | Snap all three sets to clean; hold again to bring them all back. No FREAKOUT on this row (v8.3) |

DARK closes a low-pass, adds dirt, takes the fizz off it, pushes the low end and darkens the
echoes; its level is trimmed so it stays about as loud as CLEAN. LIFT opens a high-pass up to
about 1 kHz at 70 % and holds it there. From 70 % some drive comes in, and from 80 % the last drum
hit rolls (1/8, then 1/16 at 90 %, 1/32 at 96 %, back to 1/16 at 100 %). STUTTER overrides the
roll. LIFT has no noise riser (removed in v8.3). Both sides add resonance, echo send and feedback,
starting from the FX page settings. The first 40 % of each side covers 60 % of the change; the
other 60 % of the fader is the fine part. DARK holds the resonance back a little around 85 % and
gives it all at 100 %. From 70 % each fader click uses the values tuned on the module (the Morph
tuning sheets, v8.2 and v8.3): DARK's low-pass goes from -74 (about 265 Hz) at 70 % to -80 (188 Hz)
at 80 % and -85 (141 Hz) at 100 %, its level holds 43 % of Level from 80 %; LIFT has more
resonance and holds 90 % of Level from 94 %. The tuned filter closes the same share of the way
from whatever the FX page filter is, the tuned levels are a share of the FX page Level, and the
tuned resonance is added to the curve's own. CLEAN is exactly the FX page settings, random or not.
Echoes already sounding ring out. Not saved.

## GLITCH, the second Morph set
Hold the left knob on Morph FX to step to Glitch FX, then Chop FX (the name on screen). All three keep
their positions and stack. Turn, lock, random, right hold and a short Y work on the set showing;
hold Y drops and restores all three. The two thin lines under the bar are the next two sets, when
they are not clean.

| Right turn | Does |
|---|---|
| Left of CLEAN: CRUSH | Fewer samples and bits, then a resonant squelch that opens on each hit. From 65 % it gets darker; from 80 % echo comes in (up to 40 % send, feedback 65 %, your echo time) |
| Right of CLEAN: STUTTER | Loops the last drum hit. One click per step: 1/4 (12 %), 1/8 (25), 1/16 (38), 1/32 (50), then in reverse, longer each step (v8.2): R1/8 (62), R1/4 (75), R1/2 (88), R1BAR (100) |

The STUTTER bar has a centre line: solid up to halfway, outlined beyond it for the reverse steps.

STUTTER lengths follow Jan's tempo (trig 1 with SYNC EXT). Up to R1/4 it holds one hit until you go
back to CLEAN. R1/2 and R1BAR reverse the newest audio: the half bar or bar up to the moment the loop
began. When there is less than that in memory (just after CLEAN), it starts after one beat with what
it has and grows at every seam, one beat, two beats, the whole bar, as the new audio comes in, then
stays (fixed in v8.3: it used to stay short). A new length starts at the end of the current loop. A repeat gate (trig 4) takes over the
length and direction while it is high. A steady sound with no hits loops the newest audio.
Random picks a new crush character and sometimes triplets (a T after the length). A length that does not fit the
buffer is halved, and the screen names the length it really plays (v8.2). With PSRAM (2 s) R1BAR fits at 120 BPM and
faster, below that it plays as R1/2; without PSRAM (0.52 s) R1/2 and R1BAR play as R1/4 at 120 BPM.

## CHOP, the third Morph set
PING-PONG has five steps, JUMP six, one click each (v8.3).

| Right turn | Does |
|---|---|
| Left of CLEAN: PING-PONG | On its own: a loop that turns round every repeat, PONG 1BAR, 1/2, 1/4, 1/8, 1/16 (20, 40, 60, 80, 100 %). Over STUTTER: STUTTER's loop, turned round every 1, 2, 4, 8 or 16 repeats (PONG /1 .. PONG /16) |
| Right of CLEAN: JUMP | At every seam a new length from the click's band and a random direction: JUMP 32-16 (1/32 or 1/16), 16-8, 8-4, 4-2, 2-1 (1/2 or a bar), ANY (1/32 to a bar). Steps at 17, 33, 50, 67, 83, 100 %. Every loop starts on its own grid, so it stays in time; where no length of the band fits the grid there, the longest shorter one that does plays |

On its own (STUTTER clean) Chop never loops silence: it holds the loudest drum hit of the last beat,
and if the last beat was silent it waits for the next sound. Lengths over a beat start after one beat
and grow from the hit at each seam as the audio comes in (memory allowing: without PSRAM a bar is
halved to fit). With STUTTER on, Chop shapes STUTTER's loop and STUTTER's hit. Random on Chop rolls
new JUMP dice (a *), right hold goes back to the standard dice. The repeat gate wins over both.

## CV on the sets (v8.3)
On Jan's CV page, TG FX (after ALL) with PM MO, GL or CH steers Morph FX, Glitch FX or Chop FX from
one input each: the set plays its knob position + u x 200 (u = V / 5 x AT + OS, as everywhere),
held to -100..100. Morph FX follows at once. Glitch FX and Chop FX take the nearest click and change
on the beat, so a loop never changes length halfway. The PLAY row then shows a * before the value,
and bars and value show what plays. The CV status line reads e.g. FX Glitch 0>25 (knob > played).

## When FX is in the audio path
Whenever Jan's Freakout is the current app, from power on, on every Jan's page. It is clean
until played, so with MONO L the left input is on both outputs straight away. While it is in, you
hear the input through FX, not Quadrants, and FX uses processor time. Opening the app menu gives
the outputs back to Quadrants.

FX settings are NOT saved yet: they reset at power off (Clean kick too). CV on the sets is part of
Jan's CV page, so it is saved with Jan's settings.

Memory: without PSRAM, 0.75 s of echo and 0.52 s of repeat (about 155 KB of RAM2), taken the
first time Jan's opens and kept until power off. With PSRAM, 2 s each. An echo note longer than
the buffer is halved so it stays in time (without PSRAM: 1/4 at 80 BPM or slower).

## Changes to existing files
- apps/JansFreakout.h: hooks, the Morph FX screen and TG FX, all under JF_FX. apps/JF_Engine.h: BeatSeconds()
  and the FX target of the CV inputs (fx_u, fx_on; built in every image, used only with the flag).
- AudioIO.cpp/.h: output switch between Quadrants and FX (only with the flag).
- platformio.ini: adds the flag.
- util/util_settings.h: app settings tables stay in flash instead of RAM1 (all apps). This
  brought T41_audio back over the 20,000 byte RAM1 floor.

## Status
Computer tests pass (software/test/fx, 5 suites, also under ASan/UBSan; the Glitch suite covers the
long reverse growing after CLEAN, every Chop step, the loudest-hit hold, waiting on silence, PONG /4,
the JUMP bands and grid, and Clean kick). FX_Page.h itself is checked on a PC stub of the Teensy
audio side (screen names, sets, short and hold Y, CV on the sets, Clean kick row), and the app is
compiled and run with the real FX_Page.h (the v8.1, v8.2 and v8.3 suites). Heard on the module
(v8.2): Morph FX, STUTTER, Chop FX, the tuning. Not yet heard: everything marked v8.3.

## Test on the module
The test steps are in the one test sheet, "Jan's Freakout module tests", tab v8.3 Tests.
