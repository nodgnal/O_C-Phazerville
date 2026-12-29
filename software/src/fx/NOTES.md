# Freakout FX - effects inside Jan's Freakout

Part of Jan's Freakout since 8.0 (one branch, beta-freakout, from 8.1). Flag ENABLE_APP_FREAKOUT_FX,
on in custom_T41_flags: the T41 and T41_audio images have FX, T41_MTP does not. The FX page is
last in the A/B list (after GLOBAL), so from PLAY one press of A (up) opens it, and one press of
B returns. A short guide for players is docs/nodgnal/JansFreakout-v8.1-FX-quick-start.pdf;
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
Echo vol, Repeat (1/16, 1/8, 1/4), Reverse, Level, Input (MONO L by default, or STEREO).

The header reads FX, DRY, THROW, REPEAT, MORPH, GLITCH or CHOP (those three while that set is off
CLEAN), or NO MEM.

## Morph FX, on Jan's PLAY page
Morph FX is the last setting on the left knob (one click anticlockwise from Seed).

| Control | Does |
|---|---|
| Right turn | Fader, 5 % a click to 40 %, then 2 %: DARK 100 % (darkest) down to CLEAN, then LIFT up to 100 % |
| Left hold | Step through the sets: Morph FX, Glitch FX, Chop FX (v8.2), then Morph FX again |
| Left press | Lock / unlock the fader (name inverted = locked) |
| Right press | Random: new echo time, resonance, send and feedback for Morph. A * shows |
| Right hold | Back to the standard Morph sound |
| Y press | Snap every set to clean; press again to jump back (works when locked) |
| Y hold | FREAKOUT, as before |

DARK closes a low-pass (to about 95 Hz), adds dirt, takes the fizz off it, pushes the low end
and darkens the echoes; its level is trimmed so it stays about as loud as CLEAN. LIFT
opens a high-pass up to about 1 kHz at 70 % and holds it there. From 70 % some drive comes in,
from 80 % the last drum hit rolls (1/8, then 1/16 at 90 %, 1/32 at 96 %, back to 1/16 at
100 %), and from 80 % a noise riser rises gently in level and pitch, then faster from 96 %. The riser is steady while the drums play (it
does not pump with the hits or the roll) and fades out about 1 s after they stop. STUTTER overrides the roll. Both sides add resonance, echo send and
feedback, starting from the FX page settings. The first 40 % of each side covers 60 % of the
change; the other 60 % of the fader is the fine part. DARK holds the resonance back a little
around 85 % and gives it all at 100 %. From 70 % each fader click uses the values tuned on the
module in v8.2 (the Morph tuning sheet): DARK stays louder at the top (41 % of Level at 100 %),
LIFT has more resonance, a gentler riser, and holds 90 % of Level from 94 %. The tuned levels
are a share of the FX page Level, and the tuned resonance is added to the curve's own. CLEAN is exactly the FX page settings, random or
not. Echoes already sounding ring out. Not saved.

## GLITCH, the second Morph set
Hold the left knob on Morph FX to step to Glitch FX, then Chop FX (the name on screen). All three keep their positions and
stack. Turn, lock, random and right hold work on the set showing; Y drops and restores all three.
The two thin lines under the bar are the next two sets, when they are not clean.

| Right turn | Does |
|---|---|
| Left of CLEAN: CRUSH | Fewer samples and bits, then a resonant squelch that opens on each hit. From 65 % it gets darker; from 80 % echo comes in (up to 40 % send, feedback 65 %, your echo time) |
| Right of CLEAN: STUTTER | Loops the last drum hit. One click per step: 1/4 (12 %), 1/8 (25), 1/16 (38), 1/32 (50), then in reverse, longer each step (v8.2): R1/8 (62), R1/4 (75), R1/2 (88), R1BAR (100) |

The STUTTER bar has a centre line: solid up to halfway, outlined beyond it for the reverse steps.

STUTTER lengths follow Jan's tempo (trig 1 with SYNC EXT). Up to R1/4 it holds one hit until you go back to
CLEAN. R1/2 and R1BAR reverse the newest audio at once: the half bar or bar up to the moment the loop
began (stepped up from a held hit, the bar up to just after that hit). After CLEAN it needs a moment of new audio before it can grab again. A new length starts at
the end of the current loop. A repeat gate (trig 4) takes over the
length and direction while it is high. A steady sound with no hits loops the newest audio.
Random picks a new crush character and sometimes triplets (a T after the length). A length that does not fit the
buffer is halved, and the screen names the length it really plays (v8.2). With PSRAM (2 s) R1BAR fits at 120 BPM and
faster, below that it plays as R1/2; without PSRAM (0.52 s) R1/2 and R1BAR play as R1/4 at 120 BPM.

## CHOP, the third Morph set (v8.2)
Two ways to cut up a loop, four steps a side, one click each.

| Right turn | Does |
|---|---|
| Left of CLEAN: PING-PONG | Every repeat of the loop turns round: forward, reverse, forward... Steps 25, 50, 75, 100 % = PONG 1/4, 1/8, 1/16, 1/32 when Chop holds the hit itself |
| Right of CLEAN: JUMP | At each seam the loop may jump to a new length (1/4, 1/8, 1/16 or 1/32) and direction. Steps 25, 50, 75, 100 % = the chance a seam jumps. Every loop starts on its own grid, so it stays in time |

With STUTTER on (Glitch FX right of CLEAN), Chop shapes STUTTER's loop: PING-PONG turns STUTTER's
length round each time (the screen reads PONG ON) and JUMP jumps away from it. With STUTTER clean,
Chop holds the last hit itself (PONG at its step length, JUMP starting at 1/8). Random on Chop
rolls new JUMP dice (a *), right hold goes back to the standard dice. The repeat gate wins over both.

## When FX is in the audio path
Whenever Jan's Freakout is the current app, from power on, on every Jan's page. It is clean
until played, so with MONO L the left input is on both outputs straight away. While it is in, you
hear the input through FX, not Quadrants, and FX uses processor time. Opening the app menu gives
the outputs back to Quadrants.

FX settings are NOT saved yet: they reset at power off. FX adds nothing to Jan's save.

Memory: without PSRAM, 0.75 s of echo and 0.52 s of repeat (about 155 KB of RAM2), taken the
first time Jan's opens and kept until power off. With PSRAM, 2 s each. An echo note longer than
the buffer is halved so it stays in time (without PSRAM: 1/4 at 80 BPM or slower).

## Changes to existing files
- apps/JansFreakout.h: hooks and the Morph FX screen, all under JF_FX. apps/JF_Engine.h: BeatSeconds().
- AudioIO.cpp/.h: output switch between Quadrants and FX (only with the flag).
- platformio.ini: adds the flag.
- util/util_settings.h: app settings tables stay in flash instead of RAM1 (all apps). This
  brought T41_audio back over the 20,000 byte RAM1 floor.

## Status
Computer tests pass (software/test/fx, 5 suites, also under ASan/UBSan; the Glitch suite covers the long
reverse and Chop). FX_Page.h itself is checked on a PC stub of the Teensy audio side (screen names, sets, Y). Both audio builds compile and link with gcc 13 outside PlatformIO;
MTP is only built on the user's PC. The FX page with the MONO L start-up has been built there
(RAM1 check cleared) and run on the module, and so have STUTTER and LIFT. Not yet heard on the
module: the DARK level trim, the CRUSH low-pass and echo, the steady riser (v8.1), the v8.2
top-end tuning from 70 %, the v8.2 long reverse (R1/2, R1BAR) and Chop FX.

## Test on the module
1. Back up presets; keep your current firmware file.
2. Build as usual and note RAM1 free and spare fast memory for each image.
3. From power on, mono into the left input is heard on both outputs while Morph FX is CLEAN.
4. Jan's runs as before; page squares show one more page.
5. Press A from PLAY: filter OFF, Level 100, Send 0 sounds like a direct patch.
6. Press Z: lanes run while you stay on FX, and audio is unaffected.
7. Sweep the filter and use dry compare: no clicks or bangs.
8. Hold Y on a snare: it echoes in time. Change BPM on GLOBAL: the echo follows.
9. Hold X: the break loops in time. Release: straight back to live. X lanes are not dropped.
10. External clock on trigger 1: echo follows it.
11. Gates on triggers 3 and 4 work from the PLAY page.
12. Screen says NO MEM? Note it and stop.
13. PLAY, one click anticlockwise: Morph FX. DARK gets deep and heavy. LIFT thins up to 70 %, the
    roll and the steady noise riser from 80 % (no pumping). Left press locks, right press randomises, right hold goes
    back, Y: clean, Y: back.
14. DARK from 50 to 100 % sits about level with CLEAN. Compare LIFT 100 %; watch for CLP.
15. Sweep fast through CLEAN after a random press: no bang as the echo time changes.
16. Open the app menu, go to Quadrants: its audio still works. Return to Jan's: FX is back.
17. Hold left: Glitch FX. Left crushes, darker from 65 % with echo from 80 %; right steps the stutter 1/4 to 1/32, then in reverse.
18. Leave DARK on and add STUTTER: both heard. Y: both clean; Y: both back. No bangs.
18a. (v8.2) STUTTER past halfway: R1/8, R1/4, R1/2, R1BAR. R1/2 and R1BAR start at once with the last
    half bar / bar reversed. The screen names what plays (without PSRAM: R1/4).
18b. (v8.2) Hold left twice: Chop FX. Left: PONG 1/4 to 1/32, each repeat turns round. Right: JUMP,
    more jumps per click, always in time. With STUTTER on: PONG ON turns STUTTER's loop round.
    Two thin lines under the bar show the other two sets. Y drops all three.
19. Listen for dropouts with DARK, CRUSH and echo all at full.
