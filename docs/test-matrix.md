# Test matrix (#3)

Spec: `spec/arp-spec.md` (wins on conflict). Modules `Mnn`: `docs/architecture.md` S-SEQ-1000003–S-SEQ-1000006.

## Conventions
- Navigation: sections are `## Tests for S-SEQ-<n>: ...` (match the spec section anchor). `grep -n '^## Tests for S-SEQ-9:' docs/test-matrix.md` to find a block, or `grep -n '| S-SEQ-9 |' docs/test-matrix.md` for its IDs (the requirement number is `section*10000 + subsection*100 + n`); `grep -n 'M14' docs/test-matrix.md` for a module's rows. Test files: `tests/core/<Module>Tests.cpp` (see `docs/module-map.md`, `tests/README.md`). Do not read this file whole.
- ID `REQ-SEQ-<NN>`, Catch2 tag `[REQ-SEQ-<NN>]` + module tag `[Mnn]`. One test may carry several IDs.
- Defaults (S-SEQ-20) unless stated: 120 bpm, 48 kHz → 1 beat = 24000 samples; 1/16 step = 0.25 beat = 6000 samples; 16 steps, gate 100, out ch 1, transpose 0, Thru off, Consume on, chord in ch 1.
- Notation: `NOn(ch,pitch,vel)`, `NOff(ch,pitch)`, `@b` = beat, `@s` = sample (absolute), `L1..L8` = lanes (L1 = chord-follow idx 0 if unspecified), `T+`/`T-` = transport start/stop, `loc(b)` = locate.
- Status: `todo` = test not yet written; `n/t` = not testable (reason). Owner issue ticks `todo` → `done` in its PR.
- Invariants after every scenario (arch S-SEQ-1000011): each Note-On has one Note-Off by stop/bypass flush; offsets non-decreasing; 0 allocations in `processBlock`.

## Tests for S-SEQ-3: Input

| ID | Section | Rule | Module | Scenario | Issue | Status |
|---|---|---|---|---|---|---|
| REQ-SEQ-30101 | S-SEQ-301 | Chord = held notes; Note-On adds, Note-Off removes | M07 | NOn 60, 64, 67; NOff 64 → chord {60,67} | #7 | done |
| REQ-SEQ-30102 | S-SEQ-301 | Note-On vel 0 = Note-Off | M07 | NOn(1,60,100); NOn(1,60,0) → chord empty | #7 | done |
| REQ-SEQ-30103 | S-SEQ-301 | Pitch at most once; repeat Note-On replaces | M07 | NOn 60 vel 50; NOn 60 vel 90 → size 1, vel 90 | #7 | done |
| REQ-SEQ-30104 | S-SEQ-301 | Pedal per channel: held after Note-Off while CC64 ≥ 64 | M07 | CC64=127 ch1; NOn/NOff 60 ch1 → still in chord; same on ch2 w/o pedal → gone | #7 | done |
| REQ-SEQ-30105 | S-SEQ-301 | Pedal off (<64) releases all unheld notes | M07 | continue REQ-SEQ-30104; CC64=63 → chord empty; keys still down stay | #7 | done |
| REQ-SEQ-30106 | S-SEQ-301 | Pedal logic equal for channel-mode lanes | M07,M08 | L2 channel 3; pedal ch3 on; NOn/NOff 60 ch3 → L2 keeps playing until pedal off | #7 | todo |
| REQ-SEQ-30107 | S-SEQ-301 | Threshold: 63 off, 64 on | M07 | CC64=63 → no hold; 64 → hold | #7 | done |
| REQ-SEQ-30201 | S-SEQ-302 | Chord-follow uses only chord input channel | M07,M08 | chord ch=2; NOn(1,60), NOn(2,64) → chord {64} | #7 | done |
| REQ-SEQ-30202 | S-SEQ-302 | Chord input channel range 1–16, change takes effect | M07,M20 | change ch 1→5 mid-play; chord rebuilt from ch5 held notes | #7,#13 | done |
| REQ-SEQ-30203 | S-SEQ-302 | Channel mode independent per lane | M08 | L1 ch3, L2 ch5; NOn ch3, ch5 → each lane own note | #7 | done |
| REQ-SEQ-30301 | S-SEQ-303 | Thru off: no input notes out; Thru on: all 16 ch passed | M16 | Thru off: NOn → no output. Thru on: NOn ch1..16 → 16 outputs | #11 | todo |
| REQ-SEQ-30302 | S-SEQ-303 | Consume on: followed channels not passed, even Thru on | M16 | Thru on, Consume on, chord ch1, L2 ch3: NOn ch1,3 blocked; ch2 passes | #11 | todo |
| REQ-SEQ-30303 | S-SEQ-303 | Consume off: followed channels pass if Thru on | M16 | same, Consume off → ch1,3 pass | #11 | todo |
| REQ-SEQ-30304 | S-SEQ-303 | Per-note tracking: Note-Off passed iff Note-On passed | M16 | Thru on NOn 60; Thru off; NOff 60 → NOff passed. Reverse: Thru off NOn; on; NOff → blocked | #11 | todo |
| REQ-SEQ-30305 | S-SEQ-303 | Tracking immune to Consume/follow-channel changes | M16 | NOn passed; Consume on + follow ch added; NOff → passed | #11 | todo |
| REQ-SEQ-30306 | S-SEQ-303 | Pedal does not alter pass-through Note-Off | M16 | Thru on; CC64 on; NOn/NOff 60 → NOff passed immediately, CC64 passed | #11 | todo |
| REQ-SEQ-30307 | S-SEQ-303 | CC, PB, AT, PC always passed, any Thru/Consume | M16 | Thru off Consume on: CC1, PB, AT, PC pass unchanged | #11,#12 | todo |
| REQ-SEQ-30308 | S-SEQ-303 | CC64 passed and interpreted | M16,M07 | CC64 ch1 → in output and hold active | #11 | todo |
| REQ-SEQ-30309 | S-SEQ-303 | CC120/CC123 only passed, no internal reset | M16,M11 | lane sounding; CC123 in → passed, lane notes unaffected | #11 | todo |
| REQ-SEQ-30310 | S-SEQ-303 | Thru, Consume automatable | M20 | layout contains params, in param list | #13 | done |
| REQ-SEQ-30401 | S-SEQ-304 | Sort ascending; idx 0 = lowest | M07,M08 | NOn 67,60,64 → idx0=60, idx1=64, idx2=67 | #7 | done |

## Tests for S-SEQ-4: Lanes

| ID | Section | Rule | Module | Scenario | Issue | Status |
|---|---|---|---|---|---|---|
| REQ-SEQ-40001 | S-SEQ-4 | Exactly 8 lanes | M01,M12 | `laneCount == 8`; config has 8 lanes | #5,#10 | todo |
| REQ-SEQ-40002 | S-SEQ-4 | Lane color: no effect on MIDI | M14 | two runs differing only in lane colors → identical output | #10,#14 | todo |
| REQ-SEQ-40003 | S-SEQ-4 | Lane color persistence: 8 colors saved/loaded exactly (opaque RGB) | M21,M22 | set L1..L8 distinct RGB; state save → load → same 8 values; preset save → load likewise | #14 | done |
| REQ-SEQ-40004 | S-SEQ-4 | Lane color in state, not a host parameter | M20,M22 | color absent from APVTS param list; present in state XML | #13,#14 | done |
| REQ-SEQ-40005 | S-SEQ-4/S-SEQ-20 | Default palette: 8 distinct colors in lane order | M01,M21 | `defaultLaneColor(i)` = palette[i]; all 8 distinct | #5,#14 | done |
| REQ-SEQ-40006 | S-SEQ-4/S-SEQ-14 | Changing one lane's color leaves others unchanged | M21 | `setLaneColor(2, c)` → lanes ≠2 equal before | #14,#15 | done |
| REQ-SEQ-40007 | S-SEQ-4/S-SEQ-13 | Color migration: older state without colors → defaults; invalid/missing channel clamped | M22 | v1 fixture w/o colors → palette; color attr 300 → 255 | #14 | done |
| REQ-SEQ-40101 | S-SEQ-401 | Lanes non-exclusive | M14,M17 | L1, L2 both idx 0, chord {60} → both output | #10,#11 | todo |
| REQ-SEQ-40201 | S-SEQ-402 | idx ≥ chord size → silent | M08,M14 | chord {60,64}, L idx 2 → no output | #7,#10 | todo |
| REQ-SEQ-40202 | S-SEQ-402 | Lane plays as soon as chord big enough | M08,M14 | idx 2, chord {60,64}; NOn 67 mid-step → plays from next step start | #7,#10 | todo |
| REQ-SEQ-40203 | S-SEQ-402 | Empty chord → silent | M08,M14 | no notes → no output | #7,#10 | todo |
| REQ-SEQ-40204 | S-SEQ-402 | Index larger than chord (edge, S-SEQ-18) | M08,M14 | idx 15 with chord of 3 → silent, no hang, no crash | #7,#10 | todo |
| REQ-SEQ-40205 | S-SEQ-402 | Chord re-sorting: release with others held → lane switches pitch at next step start | M08,M14 | chord {60,64,67}, idx 1 sounds 64; NOff 64 → idx 1 now 67; running note unchanged, next step plays 67; no Note-Off for 64 forced | #7,#10 | todo |
| REQ-SEQ-40206 | S-SEQ-402 | Re-sort is not a release | M14 | as REQ-SEQ-40205; no immediate stop | #10 | todo |
| REQ-SEQ-40207 | S-SEQ-402 | Source completely empty → immediate stop | M14 | chord {60}, idx 0 sounding; NOff 60 mid-step → Note-Off at that sample | #10 | todo |
| REQ-SEQ-40208 | S-SEQ-402 | Idx drops out of chord by release → immediate stop | M14 | chord {60,64}, idx 1 sounding; NOff 64 → immediate Note-Off | #10 | todo |
| REQ-SEQ-40209 | S-SEQ-402 | Follow idx range 0–15; out-of-range clamped | M12,M20 | 16 → 15; −1 → 0 | #10,#13 | done |
| REQ-SEQ-40301 | S-SEQ-403 | Channel mode follows most recent note on channel | M08 | NOn 60 ch3, NOn 64 ch3 → plays 64 | #7 | done |
| REQ-SEQ-40302 | S-SEQ-403 | No note stack: release of followed note stops lane even if older held | M08,M14 | NOn 60, NOn 64; NOff 64 → lane stops immediately, 60 not resumed | #7,#10 | todo |
| REQ-SEQ-40303 | S-SEQ-403 | Silent before first note on channel | M08 | no notes → no output | #7 | done |
| REQ-SEQ-40304 | S-SEQ-403 | Release of older (non-followed) note has no effect | M08 | NOn 60, NOn 64; NOff 60 → still playing 64 | #7 | done |
| REQ-SEQ-40401 | S-SEQ-404 | New note adopted at next step start | M14 | L1 idx 0 sounding 60 on step k; NOn 48 at step k+0.5 → step k keeps 60 until its end; step k+1 plays 48 | #10 | todo |
| REQ-SEQ-40402 | S-SEQ-404 | Source release overrides quantization | M14 | see REQ-SEQ-40207 | #10 | todo |
| REQ-SEQ-40403 | S-SEQ-404 (D-SEQ-60) | Chord change at the exact step sample plays the new chord on that step, even if the host PPQ is slightly ahead; a change one sample after the step waits for the next step | M04, M17 | 1/8 lane, gate 100 %, chord change at step 0 of loop 2; PPQ ahead 0 / 0.001 / 0.4 / 0.9 samples; mid-block and step on block end; change +1 sample → old pitch at the step | — | done |
| REQ-SEQ-40404 | S-SEQ-402/S-SEQ-404/S-SEQ-5/S-SEQ-10 | On-grid four-note chord changes preserve half-note text-grid bar starts | M19 | `[half-note-chords]`: lane 6, index 2/3, output 12, gate 103 %, grid `1/2, 1/8, 1/8, 1/16, 1/16, 1/16, 1/32, 1/32`; inactive Base step count 7; 120/121 BPM, blocks 480/4096, startup input at beat zero + 0/1 samples: all 32 onsets have expected samples/pitches and each half-note survives to beat 2 | — | done |
| REQ-SEQ-40501 | S-SEQ-405 | Position continues during silence | M13,M14 | chord empty for 2.0 beats; NOn at beat 2.1 → first note at next grid step (step 9 of 16) | #10 | todo |
| REQ-SEQ-40502 | S-SEQ-405 | Legato changes never affect position | M14 | chord changes at various times → note starts stay on grid | #10 | todo |
| REQ-SEQ-40503 | S-SEQ-405 | Mute does not stop position | M14 | mute 1 beat, unmute → next step is beat-aligned (step 5) | #10 | todo |
| REQ-SEQ-40504 | S-SEQ-405 | No reset-on-input | M14 | NOn mid-loop → no restart to step 1 | #10 | todo |
| REQ-SEQ-40601 | S-SEQ-406 | Latch off: release stops lane (S-SEQ-902) | M14 | see REQ-SEQ-40207 | #10 | todo |
| REQ-SEQ-40602 | S-SEQ-406 | Latch on: continue on last followed note after release | M14 | latch on; NOn 60; NOff 60 → lane keeps playing 60 | #10 | todo |
| REQ-SEQ-40603 | S-SEQ-406 | Latch on: new note updates followed note at next step start | M14 | latch; NOn 60; NOn 64 mid-step; NOff all → step+1 plays 64 | #10 | todo |
| REQ-SEQ-40604 | S-SEQ-406 | Latch ends on transport stop/mute/bypass/latch off: Note-Offs + memory cleared | M14,M17 | latch sounding; each of T-, mute, bypass, latch off → all lane Note-Offs at once; memory empty | #10,#11 | todo |
| REQ-SEQ-40605 | S-SEQ-406 | Latch param stays after mute/stop | M14 | mute → config.latch still on | #10 | todo |
| REQ-SEQ-40606 | S-SEQ-406 | After un-mute/restart: plays only if source has held note now; latch memory not restored | M14,M17 | latch; release; mute; unmute → silent; with key held → plays | #10,#11 | todo |
| REQ-SEQ-40607 | S-SEQ-406 | Latch velocity: most recent followed note's velocity | M14,M09 | latch; NOn 60 vel 100; release; NOn 64 vel 40 → next step vel 40 | #10 | todo |
| REQ-SEQ-40608 | S-SEQ-406 | Latch automatable | M20 | param exists | #13 | done |
| REQ-SEQ-40701 | S-SEQ-407 | Normal solo click toggles membership; multiple lanes may be soloed; clicking the last solo off clears the overlay | M19 | add two lanes, remove each, verify mask and effective-muted lanes | — | done |
| REQ-SEQ-40702 | S-SEQ-407 | Shift-click replaces the solo set with exactly the clicked lane | M19 | solo multiple lanes, Shift-click another and then the same lane | — | done |
| REQ-SEQ-40703 | S-SEQ-407 | Solo overlays but never changes manual Mute parameters | M19,M20 | solo mask mutes non-solo lanes; manual mutes remain; empty mask restores manual state | — | done |
| REQ-SEQ-40901 | S-SEQ-409 | `Never` (REQ-SEQ-40001) | M14 | chord changes, new notes mid-pattern → step sequence unchanged | — | done |
| REQ-SEQ-40902 | S-SEQ-409 | `ChordChange` (REQ-SEQ-40002) | M14,M08 | NOn adds chord note → step 0 at boundary; NOn same held pitch → no restart | — | done |
| REQ-SEQ-40903 | S-SEQ-409 | `LaneNoteChange` (REQ-SEQ-40003) | M14 | idx 0: add top note → no restart; change lowest → restart | — | done |
| REQ-SEQ-40904 | S-SEQ-409 | `FirstNote`, incl. latch (REQ-SEQ-40004, REQ-SEQ-40012) | M14 | release all, NOn → restart; second NOn while held → none | — | done |
| REQ-SEQ-40905 | S-SEQ-409 | Quantize boundaries (REQ-SEQ-40005, REQ-SEQ-40011) | M14,M13 | trigger at @0.6 → `Immediate` @0.6, `NextStep` @0.75; swung next step uses effective start | — | done |
| REQ-SEQ-40906 | S-SEQ-409 | Voices released, latch kept (REQ-SEQ-40006, REQ-SEQ-40010) | M14,M11 | sounding note gets Note-Off at boundary; released keys with latch still play after restart | — | done |
| REQ-SEQ-40907 | S-SEQ-409 | No double trigger (REQ-SEQ-40007) | M14 | trigger right after T+ at @0 → no second step 0; `NextStep` boundary = one trigger | — | done |
| REQ-SEQ-40908 | S-SEQ-409 | One restart per boundary (REQ-SEQ-40008) | M14 | two chord changes before @1 → one restart | — | done |
| REQ-SEQ-40909 | S-SEQ-409 | Note at the boundary (REQ-SEQ-40009) | M14 | chord changes twice before boundary → newest note plays | — | done |
| REQ-SEQ-40910 | S-SEQ-409 | Parameters, state load fallback (S-SEQ-12, S-SEQ-13, S-SEQ-20) | M20,M22 | layout; state load without attributes; `restartMode="everyNoteOn"` → `never` | — | done |

## Tests for S-SEQ-5: Timing

| ID | Section | Rule | Module | Scenario | Issue | Status |
|---|---|---|---|---|---|---|
| REQ-SEQ-50101 | S-SEQ-501 | Base list 1/32,1/16,1/8,1/4,1/2,1/1 | M01,M02 | lengths in beats: 0.125, 0.25, 0.5, 1, 2, 4 | #5 | todo |
| REQ-SEQ-50102 | S-SEQ-501 | Triplet = ×2/3, dotted = ×3/2 | M02,M03 | 1/8 → 1/3, 3/4 beat | #5 | todo |
| REQ-SEQ-50103 | S-SEQ-501 | Swing 0–100 %, clamped | M03,M12 | 150 → 100; −5 → 0 | #5,#10 | todo |
| REQ-SEQ-50104 | S-SEQ-501 | Swing shifts even 1-based steps backward; step 1 never | M03,M14 | 1/8, swing 100: starts (beats) 0, 0.5−0.25=0.25, 1.0, 1.25 … | #5,#10 | todo |
| REQ-SEQ-50105 | S-SEQ-501 | Shift = swing% × 50 % of step length | M03 | swing 50 → shift 0.125 beat for 1/8 | #5 | todo |
| REQ-SEQ-50106 | S-SEQ-501 | Counting restarts at step 1 each loop | M03,M13 | 7-step lane: step 8 (= step 1 of loop 2) unshifted | #5,#10 | todo |
| REQ-SEQ-50107 | S-SEQ-501 | Note length unchanged by swing | M14 | swung note length = step × gate | #10 | todo |
| REQ-SEQ-50108 | S-SEQ-501 | Swung note may overlap next step | M14,M11 | swing 100, gate 100 → note of step 2 ends where step 3 starts; no hang | #10 | todo |
| REQ-SEQ-50109 | S-SEQ-501 | Swing only for base timing, not text grid | M03,M14 | text grid + swing 100 → starts unshifted | #5,#10 | todo |
| REQ-SEQ-50110 | S-SEQ-501 | Swing: transport start on swung step position → unswung step 0 at playhead | M14 | arch D-SEQ-4 | #10 | todo |
| REQ-SEQ-50201 | S-SEQ-502 | Timing Source switch; inactive source keeps settings | M12,M21 | switch BT→TG→BT: base params and text unchanged | #10,#14 | todo |
| REQ-SEQ-50202 | S-SEQ-502 | One step-data array shared by both sources | M10,M21 | edit step 3 in BT; switch to TG → step 3 same data | #8,#14 | todo |
| REQ-SEQ-50203 | S-SEQ-502 | Source switch/step-count change: data transferred by position, surplus discarded, missing default | M10 | 8 steps with vel pattern → 12: first 8 kept, 4 default (on); → 4: first 4 kept | #8 | todo |
| REQ-SEQ-50204 | S-SEQ-502 | Format "1/8t, 1/8., 1/4" → 3 steps (1/3, 3/4, 1 beat) | M05 | parse example | #6 | todo |
| REQ-SEQ-50205 | S-SEQ-502 | Numerator exactly 1; denominators 1,2,4,8,16,32,64 | M05 | valid: 1/1…1/64; invalid: 2/4, 3/8, 1/3, 1/128, 1/0, 0/4 | #6 | todo |
| REQ-SEQ-50206 | S-SEQ-502 | Suffix t or . optional, mutually exclusive | M05 | "1/8t." invalid; "1/8." ok; "1/8t" ok | #6 | todo |
| REQ-SEQ-50207 | S-SEQ-502 | Loop length = sum of steps, unrestricted | M05,M03 | "1/1,1/1,1/1,1/1,1/1" → 20 beats | #5,#6 | todo |
| REQ-SEQ-50208 | S-SEQ-502 | Max 64 entries | M05 | 64 ok; 65 invalid | #6 | todo |
| REQ-SEQ-50209 | S-SEQ-502 | Whitespace tolerance, empty string/entry | M05 | " 1/8 ,1/4 " ok; "" and "1/8,,1/4" invalid | #6 | todo |
| REQ-SEQ-50210 | S-SEQ-502 | New text grid: step data transferred by position | M10,M21 | 3 steps (off,on,off) → 5 steps: first 3 kept, 2 default | #8,#14 | todo |
| REQ-SEQ-50211 | S-SEQ-502 | Step start positions = prefix sums of lengths | M03 | "1/4,1/8,1/8" → 0, 1, 1.5, loop 2 | #5 | todo |
| REQ-SEQ-50301 | S-SEQ-503 | Invalid entries flagged (index/range) for red marking | M05,M23 | parser returns per-entry errors with positions | #6,#15 | todo |
| REQ-SEQ-50302 | S-SEQ-503 | Invalid grid not applied; last valid kept | M05,M21 | apply invalid → active grid unchanged | #6,#14 | done |
| REQ-SEQ-50401 | S-SEQ-504 | Step count 1–64, clamped | M12 | 0 → 1; 65 → 64 | #10 | todo |
| REQ-SEQ-50402 | S-SEQ-504 | Loop length = count × step length | M03 | 7 × 1/8 = 3.5 beats | #5 | todo |
| REQ-SEQ-50403 | S-SEQ-504 | Increase: new steps on, default vel | M10 | 4 → 8 | #8 | todo |
| REQ-SEQ-50404 | S-SEQ-504 | Decrease discards; increase does not restore | M10 | set step 6 off; 8 → 4 → 8 → step 6 on | #8 | todo |
| REQ-SEQ-50405 | S-SEQ-504 | Change effective at next step start; phase re-anchored: current index kept mod new count; no skip/repeat | M13,M14 | 16 → 7 steps at step 10 (idx 9): continues idx 9 mod 7 = 2 at next step start, then 3, 4 … | #10 | todo |
| REQ-SEQ-50406 | S-SEQ-504 | Step count change: sounding notes get Note-Off (S-SEQ-903) | M14 | gate 200; change count → every note ended | #10 | todo |
| REQ-SEQ-50407 | S-SEQ-504 | Different counts per lane | M17 | L1 16, L2 7 → L2 restarts every 7 steps | #10,#11 | todo |

## Tests for S-SEQ-6: Steps

| ID | Section | Rule | Module | Scenario | Issue | Status |
|---|---|---|---|---|---|---|
| REQ-SEQ-60001 | S-SEQ-6 | Off step silent for its duration | M14 | step 2 off → no event in [0.25,0.5) | #10 | todo |
| REQ-SEQ-60002 | S-SEQ-6 | Length = step × gate / 100 | M14,M03 | 1/16, gate 50 → Note-Off 3000 samples after On | #10 | todo |
| REQ-SEQ-60003 | S-SEQ-6 | Gate range 1–200, clamped; default 100 | M12 | 0 → 1; 500 → 200 | #10 | todo |
| REQ-SEQ-60004 | S-SEQ-6 | Gate > 100: overlap, polyphonic | M14,M11 | gate 200, chord idx 0: Note-On of step k+1 happens while k sounding (different pitch: both sound; same pitch: retrigger S-SEQ-901) | #10 | todo |
| REQ-SEQ-60005 | S-SEQ-6 | Gate 1 %: minimal note length ≥ 1 sample, Note-Off after On | M04,M14 | 1/32 gate 1 at 48 kHz → On, Off ≥ 1 sample later | #5,#10 | todo |
| REQ-SEQ-60006 | S-SEQ-6 | Gate automatable | M20 | param exists | #13 | done |

## Tests for S-SEQ-7: Velocity

| ID | Section | Rule | Module | Scenario | Issue | Status |
|---|---|---|---|---|---|---|
| REQ-SEQ-70001 | S-SEQ-7 | Default mode incoming velocity | M09,M12 | fresh lane → incoming | #8,#10 | todo |
| REQ-SEQ-70002 | S-SEQ-7 | Each step stores value per mode; switch restores | M10 | set by-step 80, delta −20; switch incoming → by-step → 80 still there; delta −20 still there | #8 | todo |
| REQ-SEQ-70003 | S-SEQ-7 | No mode overwrites another's values | M10 | write relative 150 → by-step unchanged | #8 | todo |
| REQ-SEQ-70101 | S-SEQ-701 | Incoming: note vel = input vel | M09 | input 90 → 90; step values ignored | #8 | todo |
| REQ-SEQ-70102 | S-SEQ-701 | By step: absolute 0–127 | M09 | step 100, input 20 → 100 | #8 | todo |
| REQ-SEQ-70103 | S-SEQ-701 | Delta: input + delta (−127…+127) | M09 | input 100, delta −30 → 70 | #8 | todo |
| REQ-SEQ-70104 | S-SEQ-701 | Relative: input × pct / 100 (0–200) | M09 | input 100, 150 % → 150 → clamp 127; 50 % → 50 | #8 | todo |
| REQ-SEQ-70201 | S-SEQ-702 | Clamp high to 127 | M09 | input 120, delta +50 → 127 | #8 | todo |
| REQ-SEQ-70202 | S-SEQ-702 | Clamp low to 0 | M09 | input 20, delta −50 → 0 | #8 | todo |
| REQ-SEQ-70203 | S-SEQ-702 | Velocity 0: no note sent, step silent | M09,M14 | by-step 0 → no Note-On, no Note-Off | #8,#10 | todo |
| REQ-SEQ-70204 | S-SEQ-702 | Velocity 0 step: position advances, other sounding voices unaffected | M14 | gate 200; step k vel 20, step k+1 delta → 0: note k continues to its scheduled Off | #10 | todo |
| REQ-SEQ-70301 | S-SEQ-703 | Input velocity sampled at step trigger | M14 | NOn vel 100; step starts; NOn same pitch vel 50 mid-step → sounding note keeps 100; next step uses 50 | #10 | todo |
| REQ-SEQ-70302 | S-SEQ-703 | Latch: last followed note's velocity | M14 | see REQ-SEQ-40607 | #10 | todo |
| REQ-SEQ-70303 | S-SEQ-703 | Mode change affects only newly triggered | M14 | change mode mid-note → running note keeps vel | #10 | todo |
| REQ-SEQ-70304 | S-SEQ-703 | Velocity mode automatable | M20 | param exists | #13 | done |

## Tests for S-SEQ-8: Output routing

| ID | Section | Rule | Module | Scenario | Issue | Status |
|---|---|---|---|---|---|---|
| REQ-SEQ-80001 | S-SEQ-8 | Output channel 1–16; default 1; never auto-changed | M12,M14 | follow ch5, out ch stays 1; out ch 7 → events on ch 7 | #10 | todo |
| REQ-SEQ-80002 | S-SEQ-8 | Out channel stored in state/presets | M22 | round-trip | #14 | done |
| REQ-SEQ-80003 | S-SEQ-8 | Transpose −24…+24; out = in + transpose | M12,M14 | 60 + 12 = 72; clamp param 30 → 24 | #10 | todo |
| REQ-SEQ-80004 | S-SEQ-8 | Pitch outside 0–127: not sent, no clamping | M14 | 120 + 24 → no event, no Note-Off; 5 − 24 → none | #10 | todo |
| REQ-SEQ-80005 | S-SEQ-8 | Unique voice id per output note | M11 | two Note-Ons → distinct ids | #9 | todo |

## Tests for S-SEQ-9: Voices

| ID | Section | Rule | Module | Scenario | Issue | Status |
|---|---|---|---|---|---|---|
| REQ-SEQ-90101 | S-SEQ-901 | Voices tracked per (channel, pitch) across lanes and pass-through | M11 | L1 and L2 same ch/pitch; pass-through same pitch | #9 | todo |
| REQ-SEQ-90102 | S-SEQ-901 | Retrigger: Note-Off then Note-On immediately, ownership transfers | M11,M17 | L1 plays 60 ch1 (gate 200); L2 triggers 60 ch1 → [NOff 60, NOn 60] same sample, in this order | #9,#11 | todo |
| REQ-SEQ-90103 | S-SEQ-901 | Previous owner's later Note-Off suppressed; released when newest ends | M11 | continue REQ-SEQ-90102; L1 end time → no event; L2 end → NOff | #9 | todo |
| REQ-SEQ-90104 | S-SEQ-901 | Cross-lane retrigger and ownership transfer (edge, S-SEQ-18) | M11,M17 | three owners chained L1→L2→L3 → one Note-Off at L3 end | #9,#11 | todo |
| REQ-SEQ-90105 | S-SEQ-901 | Retrigger vs pass-through (both directions) | M11,M16 | Thru on, key 60 ch1 passed; lane triggers 60 ch1 → [NOff, NOn]; key NOff suppressed; lane's end sends NOff. Reverse: lane voice sounding, passed NOn 60 → same retrigger | #9,#11 | todo |
| REQ-SEQ-90106 | S-SEQ-901 | Same pitch, different channel: independent voices | M11 | 60 ch1 and 60 ch2 → no retrigger | #9 | todo |
| REQ-SEQ-90107 | S-SEQ-901 | Note-Off velocity 0 | M11,M19 | all generated Note-Offs vel 0 | #9,#12 | done |
| REQ-SEQ-90108 | S-SEQ-901 | Same lane overlap same pitch (gate > 100, idx 0): retrigger | M11,M14 | gate 200: each step retriggers pitch; one Off per sound end | #10 | todo |
| REQ-SEQ-90201 | S-SEQ-902 | Release stops lane at once; Note-Offs for all sounding lane notes | M14 | gate 200 (2 overlapping); NOff source → both Offs at once | #10 | todo |
| REQ-SEQ-90202 | S-SEQ-902 | Applies to both input modes | M14 | chord-follow and channel mode variants | #10 | todo |
| REQ-SEQ-90203 | S-SEQ-902 | Latch on: no stop | M14 | see REQ-SEQ-40602 | #10 | todo |
| REQ-SEQ-90301 | S-SEQ-903 | Every Note-On gets a Note-Off: grid change | M14 | grid change at next step start, gate 200 → all sounding notes end | #10 | todo |
| REQ-SEQ-90302 | S-SEQ-903 | … step count change | M14 | see REQ-SEQ-50406 | #10 | todo |
| REQ-SEQ-90303 | S-SEQ-903 | … Timing Source change | M14 | switch BT↔TG with sounding notes | #10 | todo |
| REQ-SEQ-90304 | S-SEQ-903 | … playhead discontinuity | M17 | see REQ-SEQ-100007 | #11 | todo |
| REQ-SEQ-90305 | S-SEQ-903 | … transport stop | M17 | see REQ-SEQ-100003 | #11 | todo |
| REQ-SEQ-90306 | S-SEQ-903 | … mute | M14 | mute during note → Off at that sample | #10 | todo |
| REQ-SEQ-90307 | S-SEQ-903 | … latch end | M14 | see REQ-SEQ-40604 | #10 | todo |
| REQ-SEQ-90308 | S-SEQ-903 | … bypass | M17 | see REQ-SEQ-210002 | #11 | todo |
| REQ-SEQ-90309 | S-SEQ-903 | Note-Off guarantee property test: random event streams, invariant holds | M17 | seeded random input/params/transport 10 000 blocks → no hanging notes after final stop | #11 | todo |
| REQ-SEQ-90401 | S-SEQ-904 | ≤ 32 voices per lane (owned voices) | M11,M14 | gate 200, 1/32 steps, rotating pitches (≥ 33 distinct via transpose changes) → owned count never > 32 | #9,#10 | todo |
| REQ-SEQ-90402 | S-SEQ-904 | Over limit: oldest voice gets Note-Off before new Note-On | M11 | 33rd Note-On: [NOff oldest, NOn new] | #9 | todo |
| REQ-SEQ-90403 | S-SEQ-904 | Limit counts owned voices only (transferred ownership not counted) | M11 | L1 owns 32; L2 steals one → L1 owns 31; L1 new note no eviction | #9 | todo |
| REQ-SEQ-90404 | S-SEQ-904 | Limit per lane, not global | M11 | 8 lanes × 32 = 256 ok | #9 | todo |

## Tests for S-SEQ-10: Transport

| ID | Section | Rule | Module | Scenario | Issue | Status |
|---|---|---|---|---|---|---|
| REQ-SEQ-100001 | S-SEQ-1001 | Legacy callback-relative startup | M15,M17 | Replace the old immediate-step-1 assertion with coverage for `REQ-SEQ-900001`–`REQ-SEQ-900004` | #11 | superseded |
| REQ-SEQ-100002 | S-SEQ-1001 | Legacy arbitrary-PPQ anchor | M13 | Covered by the replacement startup scenarios below | #10,#11 | superseded |
| REQ-SEQ-100003 | S-SEQ-10 | Stop: all lanes stop, Note-Offs for all sounding notes | M17 | sounding gate 200; T- → all Offs at stop sample | #11 | todo |
| REQ-SEQ-100004 | S-SEQ-10 | Without transport: silent, no internal clock | M17 | transport never started + notes held → no output | #11 | todo |
| REQ-SEQ-100005 | S-SEQ-1001 (`REQ-SEQ-900008`) | Held-key startup coverage | M17 | NOn before T+; compare on-grid and between-step starts without another key press | #11 | todo |
| REQ-SEQ-100006 | S-SEQ-10 | Stop clears latch memory only | M14,M17 | see REQ-SEQ-40604/REQ-SEQ-40606; held-note state intact | #11 | todo |
| REQ-SEQ-100007 | S-SEQ-10 | Playhead discontinuity (backward, forward beyond one buffer): Note-Offs, pending changes applied, position re-derived | M15,M17 | loop wrap 8→0; locate 4→100 → Offs; pending grid change applied; position = (playhead − offset) mod loop; offset unchanged | #11 | todo |
| REQ-SEQ-100008 | S-SEQ-1001 (`REQ-SEQ-900007`) | Phase lifecycle coverage | M13 | Compare locate, loop wrap and bypass resume before and after a live grid change or input restart | #10,#11 | todo |
| REQ-SEQ-100009 | S-SEQ-10 | Position formula (playhead − offset) mod loop in beats | M13 | offset 1.0, playhead 5.5, loop 4 → 0.5 | #10 | todo |
| REQ-SEQ-100010 | S-SEQ-10 | Tempo change: step positions and Note-Off times follow (beats) | M14,M04 | 120 → 60 bpm mid-note → Off sample moves, beat unchanged | #10,#11 | todo |
| REQ-SEQ-100011 | S-SEQ-10 | Sample-accurate offsets within buffer | M04,M17 | events at expected `offset = round(beats × samplesPerBeat)`; block sizes 64/480/1024 yield identical absolute samples | #5,#11 | todo |
| REQ-SEQ-100012 | S-SEQ-10 | Forward move of ≤ one buffer is no discontinuity | M15 | normal playback block-to-block | #11 | todo |
| REQ-SEQ-100013 | S-SEQ-10 | Block splitting invariance: same absolute output for any block size | M17 | run same scenario with block sizes 32…4096 | #11 | todo |
| REQ-SEQ-100014 | S-SEQ-10 | Beats only, never samples (core stores beats) | M01–M17 | `n/t` as test; covered by REQ-SEQ-100010/REQ-SEQ-100013 | #5 | n/t: design rule, indirectly verified |
| REQ-SEQ-100015 | S-SEQ-10 (D-SEQ-59) | Host loop wrap inside a host block: discontinuity at the wrap sample, step 1 of the new pass not cut | M04, M19 | loop [0,16), 4096-sample blocks, wrap at offset 3072 → On at wrap, next Off/On one step later; `loopWrapSampleOffset` cases; loop points read only while looping | — | done |
| REQ-SEQ-100016 | S-SEQ-1003 (D-SEQ-62) | Rendezvous regression coverage | M14, M17, M19 | `[startup-input]`: projected future/nonzero step, source arrivals at 0/1/2 samples, one-sample and zero-sample blocks, same-offset pieces, tempo changes and sub-sample gate clamp; retained loop-wrap/latch cases | — | done |
| REQ-SEQ-100017 | S-SEQ-10 (D-SEQ-63) | Negative-PPQ startup is pre-roll, not the lane phase anchor | M14, M19 | `[negative-preroll]`: 0/64/960 sample lead-ins, 120/121 BPM, blocks 480/4096, source index 2/3, initial chord at beat zero + 0/1 samples, source changes at beats 6/8: all half/eighth/short steps stay on the musical grid, no pre-roll notes or short half-notes; fractional negative PPQ reaches zero at sample 1; bypassed negative startup resumes from the zero anchor | — | done |
| REQ-SEQ-900001 | S-SEQ-1001 | Project-origin initialization | M14,M17,M19 | Positive/zero/negative starts and bypassed entry; on-grid/off-grid stop/start; stop/start after an input restart | — | done |
| REQ-SEQ-900002 | S-SEQ-1001 | Project-relative entry position | M13,M14 | `LaneEngineTests`: three-step cycle at positive PPQ, nonuniform text grid, fractional boundary and swung entry; assert step identities | — | done |
| REQ-SEQ-900003 | S-SEQ-1001 | First eligible step selection | M14,M17,M19,M28 | `[host-trace-regression]`: both original captures, exact per-block MIDI against an independent musical-grid oracle; `LaneEngineTests`: before/on/after effective starts | — | done |
| REQ-SEQ-900004 | S-SEQ-1001 | No partial startup note | M14,M17 | Held source at fractional boundaries, mid-step and after a swung onset; initial silence until the selected candidate | — | done |
| REQ-SEQ-900005 | S-SEQ-1001 | Callback-boundary independence | M04,M14,M17,M19 | `SequencerCoreTests`: 96 future/nonzero-step cases across sample rates, tempos, buffers and source arrival; exact onset/gate deadlines; tempo-changing rendezvous across zero/same-offset calls; retained adapter partitions and both captures | — | done |
| REQ-SEQ-900006 | S-SEQ-1001 | Non-bar-dividing cycle coverage | M13,M14 | Three-step sixteenth lane at PPQ 64 and across PPQ 68; assert actual step identities and following boundaries | — | done |
| REQ-SEQ-900007 | S-SEQ-1001 | In-playback phase ownership | M14,M17 | Locate, loop wrap and bypass resume after re-anchoring; contrast live grid changes and each input RestartMode | — | todo |
| REQ-SEQ-900008 | S-SEQ-1001 | Live held source at entry | M14,M17 | Pre-held notes, silent source, latch cleared by stop; source input shares the selected step's output sample | — | todo |
| REQ-SEQ-900009 | S-SEQ-1002 | Pre-roll input coverage | M17,M19 | Extend `[negative-preroll]` with key replacement, release and sustain before beat zero | — | todo |
| REQ-SEQ-900010 | S-SEQ-1002 | Negative-position step suppression | M14,M19 | Retain `[negative-preroll]` cases; add swing whose effective onset precedes zero | — | todo |

## Tests for S-SEQ-11: Live changes

| ID | Section | Rule | Module | Scenario | Issue | Status |
|---|---|---|---|---|---|---|
| REQ-SEQ-110001 | S-SEQ-11 | Grid/step count/Timing Source change at next step start of that lane | M14 | change mid-step → effective at step end; other lanes independent | #10 | todo |
| REQ-SEQ-110002 | S-SEQ-11 | Step on/off + velocity edits immediate | M14,M10 | toggle upcoming step before its start → honoured; mid-step → affects only future triggers | #8,#10 | todo |
| REQ-SEQ-110003 | S-SEQ-11 | Input mode/Follow Index/Follow Channel change at next step start; release stops at once | M14 | idx 0→1 mid-step → new idx from next step | #10 | todo |
| REQ-SEQ-110004 | S-SEQ-11 | Mute/Latch immediate | M14 | see REQ-SEQ-90306, REQ-SEQ-40604 | #10 | todo |
| REQ-SEQ-110005 | S-SEQ-11 | Transpose/gate/swing/out channel change affects only new notes; sounding keep pitch, velocity, Note-Off time | M14 | transpose +12 mid-note → Off for old pitch at old time | #10 | todo |
| REQ-SEQ-110006 | S-SEQ-11 | Glitch-free: no stuck/dup notes on any parameter change | M17 | parameter fuzz + invariants | #11 | todo |
| REQ-SEQ-110007 | S-SEQ-11 | Gate change on sounding note: Off time not moved | M14 | gate 100 → 50 mid-note | #10 | todo |

## Tests for S-SEQ-12: Parameters

| ID | Section | Rule | Module | Scenario | Issue | Status |
|---|---|---|---|---|---|---|
| REQ-SEQ-120001 | S-SEQ-12 | Exact global param set: Thru, Consume, Chord Input Channel | M20 | layout IDs | #13 | done |
| REQ-SEQ-120002 | S-SEQ-12 | Exact lane param set ×8 (14 params) | M20 | layout IDs per lane | #13 | done |
| REQ-SEQ-120003 | S-SEQ-12 | Ranges and defaults match S-SEQ-20/S-SEQ-4–S-SEQ-8 | M20 | each param min/max/default | #13 | done |
| REQ-SEQ-120004 | S-SEQ-12 | Text grid, step data, colors not host parameters | M20 | absent from layout | #13 | done |
| REQ-SEQ-120005 | S-SEQ-12 | Parameter → config mapping | M20 | snapshot → `SequencerConfiguration` | #13 | done |
| REQ-SEQ-120006 | S-SEQ-12 | Param IDs stable (automation compat) | M20 | golden list of IDs | #13 | done |

## Tests for S-SEQ-13: State and presets

| ID | Section | Rule | Module | Scenario | Issue | Status |
|---|---|---|---|---|---|---|
| REQ-SEQ-130001 | S-SEQ-13 | State contains params, text grids, colors, step data | M22 | fill all; save → load → equal | #14 | done |
| REQ-SEQ-130002 | S-SEQ-13 | Preset file = JUCE ValueTree XML, same scope incl. globals | M22 | save/load preset incl. Thru, Consume, chord ch | #14 | done |
| REQ-SEQ-130003 | S-SEQ-13 | Factory presets ship and load | M24 | each factory preset loads cleanly | #16 | todo |
| REQ-SEQ-130004 | S-SEQ-13 | User folder presets listed/loaded/saved | M22 | write to temp dir, list, load | #14 | done |
| REQ-SEQ-130005 | S-SEQ-13 | Version integer in state and presets | M22 | attribute present | #14 | done |
| REQ-SEQ-130006 | S-SEQ-13 | Older version migrated (state version migration, S-SEQ-18) | M22 | v1 fixture (each older version) → current | #14 | done |
| REQ-SEQ-130007 | S-SEQ-13 | Unknown fields ignored | M22 | extra attr/child | #14 | done |
| REQ-SEQ-130008 | S-SEQ-13 | Invalid values clamped | M22 | gate 999 → 200; ch 0 → 1 | #14 | done |
| REQ-SEQ-130009 | S-SEQ-13 | Newer version → safe default state | M22 | version = current+1 → defaults | #14 | done |
| REQ-SEQ-130010 | S-SEQ-13 | Corrupt/empty data → safe default, no crash | M22 | garbage bytes | #14 | done |

## Tests for S-SEQ-14: UI

| ID | Section | Rule | Module | Scenario | Issue | Status |
|---|---|---|---|---|---|---|
| REQ-SEQ-140001 | S-SEQ-14 | Single resizable window; global bar; 8 lane rows; vertical scroll | M23 | editor construct, resize, 8 rows exist | #15 | todo |
| REQ-SEQ-140002 | S-SEQ-14 | Control strip: all lane params + Timing Source + color picker | M23 | components per lane present | #15 | todo |
| REQ-SEQ-140003 | S-SEQ-14 | Lane color used for on-step pads and drag bars; off steps neutral | M23 | `n/t` pixel level; test color selection function: on → lane color, off → neutral | #15 | todo |
| REQ-SEQ-140004 | S-SEQ-14 | Colors visible for all lanes at once, distinct by default | M23 | default palette distinct (see REQ-SEQ-40005) | #15 | todo |
| REQ-SEQ-140005 | S-SEQ-14 | Color picker changes only own lane | M23,M21 | see REQ-SEQ-40006 | #15 | todo |
| REQ-SEQ-140006 | S-SEQ-14 | Shared scale: width = loop beats × common pixels/beat; longest lane = full width | M23 | lanes of 8×1/8 and 8×1/8 → equal widths = available width | #15 | todo |
| REQ-SEQ-140007 | S-SEQ-14 | Shared scale: 12×1/8 = 8×1/8 + 4×1/8 | M23 | L1 12×1/8 (6 beats), L2 8×1/8 (4 beats), avail W: ppb = W/6; w1 = W; w2 = 4W/6; w1−w2 = 4 × (W/12) | #15 | todo |
| REQ-SEQ-140008 | S-SEQ-14 | Shared scale: 7×1/8 = 8×1/8 − 1×1/8 | M23 | L1 8×1/8, L2 7×1/8: w1 − w2 = one 1/8 width | #15 | todo |
| REQ-SEQ-140009 | S-SEQ-14 | Shared scale: 4×1/4 = 8×1/8 (equal note values, equal width; different step counts) | M23 | L1 4×1/4, L2 8×1/8 (both 4 beats) → w1 == w2; step width of 1/4 = 2 × width of 1/8 across lanes | #15 | todo |
| REQ-SEQ-140010 | S-SEQ-14 | Scale recomputed when longest loop changes (grid, step count, source) | M23 | longest lane 8 → 4 steps: ppb grows, other lanes widen proportionally | #15 | todo |
| REQ-SEQ-140011 | S-SEQ-14 | Swing does not change displayed widths | M23 | swing 0 vs 100 → identical geometry | #15 | todo |
| REQ-SEQ-140012 | S-SEQ-14 | Min step width clamp: scale raised, content wider than available, lanes scroll together | M23 | avail 400 px, 64×1/32 (8 beats) + `minimumStepDisplayWidth` → ppb = min/0.125; content > 400; shared by all lanes | #15 | todo |
| REQ-SEQ-140013 | S-SEQ-14 | Shared scale uses active timing source (text grid: sum of entries, triplet/dotted widths) | M23 | "1/8t,1/8.,1/4" widths 1/3 : 3/4 : 1 beat | #15 | todo |
| REQ-SEQ-140014 | S-SEQ-14 | Empty/all-empty lanes: width 0, no divide-by-zero | M23 | all lanes empty → ppb 0 | #15 | todo |
| REQ-SEQ-140015 | S-SEQ-14 | Step toggle click; drag bar range per mode (0–127, −127…+127, 0–200 %); numeric value while dragging | M23 | model-level: value→bar mapping + clamping | #15 | todo |
| REQ-SEQ-140016 | S-SEQ-14 | Incoming mode: drag bars disabled | M23 | enabled flag false | #15 | todo |
| REQ-SEQ-140017 | S-SEQ-14 | Playback position indicator per lane | M23 | `currentStepIndex` → x; hidden if out of range (arch S-SEQ-1000409) | #15 | todo |
| REQ-SEQ-140018 | S-SEQ-14 | Text grid editable regardless of source; invalid shown red | M23 | edit while BT active; invalid marked | #15 | todo |
| REQ-SEQ-140019 | S-SEQ-14 | Text Grid active: Base Timing, Subdivision, Swing, Step Count disabled | M23 | enabled flags | #15 | todo |
| REQ-SEQ-140020 | S-SEQ-14 | Solo button matches Mute in size, is yellow-orange, and is adjacent to Mute | M23 | automated bounds/color assertions | — | done |

## Tests for S-SEQ-15–S-SEQ-17: Implementation, architecture, real time

| ID | Section | Rule | Module | Scenario | Issue | Status |
|---|---|---|---|---|---|---|
| REQ-SEQ-150001 | S-SEQ-15 | C++20, JUCE, VST3 on Win/macOS/Linux | build | CI matrix builds all three; pluginval on the VST3 | #4,#12 | todo |
| REQ-SEQ-160101 | S-SEQ-1601 | Reusable libs have no JUCE includes | lib/* | CI/CMake check: `lib` targets do not link JUCE; grep for `juce` in `lib/` = 0 | #4 | todo |
| REQ-SEQ-160201 | S-SEQ-1602 | Timing values and modifier factors defined once | M01,M02 | static assertions + grep for literals `2.0/3`, `1.5` outside Constants | #5 | todo |
| REQ-SEQ-160202 | S-SEQ-1602 | Beats → samples: pure function of BPM and sample rate | M04 | 1 beat @120/48k = 24000; @60 = 48000; 0.25 @ 44.1k/133 bpm | #5 | todo |
| REQ-SEQ-160301 | S-SEQ-1603 | No magic constants (named, central; velocity limits in one place) | M01 | review checklist; grep for 127/32/16/8 outside `Constants.h` | #5 | n/t: code review/grep script, not a runtime test |
| REQ-SEQ-160401 | S-SEQ-1604 | Velocity modes / index selection as registered strategies, no switch chains | M08,M09 | registry lists all options; adding a test strategy needs no existing code change | #7,#8 | todo |
| REQ-SEQ-160501 | S-SEQ-1605 | One responsibility per module, narrow interfaces | all | `n/t`: design review | – | n/t: architectural review |
| REQ-SEQ-170001 | S-SEQ-17 | No allocation/locks/blocking in audio path | M17,M19 | `AllocationGuard` over every scenario path (start/stop/locate/bypass/max events) → 0 `new` | #11,#12 | done |
| REQ-SEQ-170002 | S-SEQ-17 | UI→audio via atomics/lock-free | M18 | triple buffer concurrent stress (TSan) | #12 | todo |
| REQ-SEQ-170003 | S-SEQ-17 | Invalid inputs rejected or clamped | M05,M12 | out-of-range config values, NaN tempo, negative sample count | #5,#10,#11 | todo |
| REQ-SEQ-170004 | S-SEQ-17 | No exceptions in audio path | M17 | build with `-fno-exceptions` for core or `noexcept` static asserts | #11 | todo |
| REQ-SEQ-170005 | S-SEQ-17 | RAII, no raw new/delete | all | `n/t`: lint (clang-tidy `cppcoreguidelines-owning-memory`) | #4 | n/t: static analysis |
| REQ-SEQ-170006 | S-SEQ-17 | Odd host input: 0-sample blocks, huge event counts, unsorted events | M17,M19 | arch S-SEQ-1000011 adapter cases | #11,#12 | done |

## Tests for S-SEQ-18: Edge cases (all must be tests)

| Edge case | IDs |
|---|---|
| Index larger than chord | REQ-SEQ-40201, REQ-SEQ-40204 |
| Chord re-sorting | REQ-SEQ-40205, REQ-SEQ-40206, REQ-SEQ-30401 |
| Velocity clamping and zero velocity | REQ-SEQ-70201…4 |
| Overlap / gate > 100 | REQ-SEQ-60004, REQ-SEQ-50108, REQ-SEQ-90108 |
| Retrigger and ownership transfer | REQ-SEQ-90102…5 |
| Transport startup alignment | REQ-SEQ-900001, REQ-SEQ-900002, REQ-SEQ-900003, REQ-SEQ-900004 |
| Playhead discontinuity | REQ-SEQ-100007, REQ-SEQ-100008, REQ-SEQ-100012 |
| Note-Off guarantee | REQ-SEQ-90301…9 |
| Voice limit | REQ-SEQ-90401…4 |
| Per-note pass-through | REQ-SEQ-30304…6 |
| Latch / mute / transport stop | REQ-SEQ-40601…8, REQ-SEQ-90306, REQ-SEQ-100003 |
| Swing | REQ-SEQ-50103…10 |
| Step-count re-anchoring | REQ-SEQ-50405, REQ-SEQ-50406, REQ-SEQ-50407 |
| Bypass flush | REQ-SEQ-210001…5 |
| State migration | REQ-SEQ-130006…10, REQ-SEQ-40007 |
| Lane color persistence | REQ-SEQ-40003…7 |
| Shared display scale | REQ-SEQ-140006…14 |

## Tests for S-SEQ-20: Initial state

| ID | Section | Rule | Module | Scenario | Issue | Status |
|---|---|---|---|---|---|---|
| REQ-SEQ-200001 | S-SEQ-20 | Lane defaults: Base Timing, 1/16, straight, swing 0, 16 steps all on | M12,M21 | default config/doc | #10,#14 | todo |
| REQ-SEQ-200002 | S-SEQ-20 | Vel mode incoming; chord-follow idx 0; out ch 1; transpose 0; gate 100; latch/mute off | M12 | default config | #10 | todo |
| REQ-SEQ-200003 | S-SEQ-20 | Globals: chord ch 1, Thru off, Consume on | M20 | default params | #13 | done |
| REQ-SEQ-200004 | S-SEQ-20 | Default lane colors = fixed palette in lane order | M01,M21 | see REQ-SEQ-40005 | #5,#14 | done |
| REQ-SEQ-200005 | S-SEQ-20 | Fresh plugin, chord 60 held, T+ → 16th notes on 60, vel = input, ch 1 | M17 | end-to-end: NOn(1,60,100) @0 held, T+ @beat 0 → NOn @0, @6000, @12000 …; each NOff at the next step start (@6000, …), Off before On at equal sample | #11 | todo |

## Tests for S-SEQ-21: Bypass

| ID | Section | Rule | Module | Scenario | Issue | Status |
|---|---|---|---|---|---|---|
| REQ-SEQ-210001 | S-SEQ-21 | Bypass: all input events passed unchanged | M17,M19 | any note/CC input → identical output; lanes silent | #11,#12 | done |
| REQ-SEQ-210002 | S-SEQ-21 | Entering bypass: Note-Offs for passed-through and sounding lane notes; tracking cleared | M17,M16 | Thru on key held + lane sounding; bypass → Offs for both | #11 | todo |
| REQ-SEQ-210003 | S-SEQ-21 | Lanes stop, latch ends | M14,M17 | latch memory cleared | #11 | todo |
| REQ-SEQ-210004 | S-SEQ-21 | Leaving bypass: position derived from playhead, no reset to step 1 | M13,M17 | bypass at beat 3.1, off at 5.6 → step index from formula with old offset | #11 | todo |
| REQ-SEQ-210005 | S-SEQ-21 | After bypass: Note-Off of raw passed notes follows raw (no tracking) | M16 | Note-On during bypass, Note-Off after bypass ends → Thru off, not tracked: Note-Off not passed (unmatched Off; spec silent, see Spec observations) | #11 | todo |

## Not testable / out of scope
- S-SEQ-1, S-SEQ-2, S-SEQ-19: descriptive or style rules; checked by review (REQ-SEQ-160301, REQ-SEQ-160501, REQ-SEQ-170005).
- S-SEQ-2 VST3 MIDI-effect category: verified by pluginval/manual host check (REQ-SEQ-150001).
- S-SEQ-303 "no special handling" of CC120/123 is tested as negative (REQ-SEQ-30309).

## Spec observations
None blocking. REQ-SEQ-210005: spec silent whether a Note-Off for a note begun during bypass passes after bypass ends; tests follow arch decision when #11 lands. Re-check REQ-SEQ-90105 (retrigger vs pass-through ownership) and REQ-SEQ-210005 (post-bypass raw Note-Off) against arch decisions D-SEQ-17/A-numbers when #9/#11 implement them.

## Tests for S-SEQ-22–S-SEQ-24: Lane state, commands, undo

| ID | Section | Rule | Module | Scenario | Issue | Status |
|---|---|---|---|---|---|---|
| REQ-SEQ-220001 | S-SEQ-2203 | Value semantics: copy is deep, `==` compares all properties | M26 | copy, mutate copy → original unchanged; equal after identical mutation | – | done |
| REQ-SEQ-220002 | S-SEQ-2202, S-SEQ-2204 | ValueTree round trip per lane; 8 lanes in plugin state | M26,M22 | serialize/deserialize all lanes → equal | – | done |
| REQ-SEQ-220003 | S-SEQ-2205 | Versioning: older migrated, unknown ignored, invalid clamped, newer → default | M26,M22 | per case, one lane tree | – | done |
| REQ-SEQ-230001 | S-SEQ-2304 | execute/undo/redo restore exact state; new execute clears redo | M25,M27 | execute A, B; undo, undo, redo; execute C → redo empty | – | done |
| REQ-SEQ-230002 | S-SEQ-2304 | `canUndo/canRedo/getUndoName/getRedoName` | M25 | names follow stacks; empty when none | – | done |
| REQ-SEQ-230003 | S-SEQ-2307 | Undo depth bounded (default 100) | M25 | 101 commands → oldest dropped | – | done |
| REQ-SEQ-230004 | S-SEQ-2306 | Undo yields state equal to the saved `LaneState` | M27,M26 | any command, undo → `==` previous | – | done |
| REQ-SEQ-240001 | S-SEQ-2402 | Each command produces the specified lane change within ranges; out-of-range clamped | M27 | per command incl. gate 1–200, transpose ±24, step count 1–64 | – | done |
| REQ-SEQ-240002 | S-SEQ-2405 | FillRandom deterministic for equal seed/probability; redo reproduces | M27 | execute, undo, redo → same pattern | – | done |
| REQ-SEQ-240003 | S-SEQ-2406 | Macro = one undo step, reverse-order undo | M25,M27 | FillRandom + Rotate; one undo → original | – | done |
| REQ-SEQ-240004 | S-SEQ-2408 | Registry creates commands by name; unknown name → null | M27 | register, create, list names | – | done |
| REQ-SEQ-240005 | S-SEQ-240205 | `PasteLaneCommand` deep-copies the clipboard `LaneState` into the target, keeps the target colour, clamps values, keeps step-count/text-grid invariants; undo restores the previous state; paste onto the source lane changes nothing | M27 | paste to other lane; colour kept; mute/latch pasted; undo/redo; self-paste | – | done |
| REQ-SEQ-240006 | S-SEQ-240205, S-SEQ-14 | Lane clipboard is session-local: empty clipboard → paste disabled/no-op; not serialized in state/presets; survives state load | M19, M23 | copy, paste; empty paste is a no-op (clipboard is not part of the state) | – | done |
| REQ-SEQ-240007 | S-SEQ-240206, S-SEQ-408 | `LaneOrder`/`MoveLaneCommand`: move shifts the lanes in between; same/out-of-range position is a no-op and not recorded; undo/redo restores the order; no `LaneState` or parameter changes | M21,M27 | identity; move 3→1, 1→3; adjacent; invalid | – | done |
| REQ-SEQ-240008 | S-SEQ-240204, S-SEQ-408 | `SetLaneNameCommand` truncates to 24 chars; name is part of `LaneState` and pasted by `PasteLaneCommand` | M27 | set, truncate, undo, paste | – | done |
| REQ-SEQ-240009 | S-SEQ-240202 | `FillRandomCommand`: probability clamped 0–100, step values unchanged, same seed → same pattern | M27 | covered with REQ-SEQ-240002 (equal seed, 0 %, 100 %) | – | done |
| REQ-SEQ-240010 | S-SEQ-240202 | `ArithmeticSequenceCommand` writes `start + i*difference`, switches steps on, clamps to the mode range, no-op in Incoming mode | M27 | Incoming no-op; By Step values, clamp, on-state; undo | – | done |
| REQ-SEQ-240011 | S-SEQ-240202 | `EuclideanPatternCommand` uses Bjorklund, rotates right (negative left), clamps steps/hits, switches off steps ≥ `steps` | M27 | E(3,8), E(5,8), rotation ±1, steps < active count, clamping | – | done |
| REQ-SEQ-240012 | S-SEQ-240202 | `generateRandomGrid` returns exactly `entryCount` entries summing to exactly `targetTicks` (all targets 4/1…1/64t, N 1–64, dotted/triplet mixes) | M05 | property test over seeds; sum via `noteLengthTicks` | – | done |
| REQ-SEQ-240013 | S-SEQ-240202 | Target list contains 4/1, 2/1 and all S-SEQ-502 values; default 1/1 | M05,M23 | parameter enumeration; panel default | – | done |
| REQ-SEQ-240014 | S-SEQ-240202 | Only allowed (denominator, subdivision) values appear; repeats allowed | M05 | single allowed value; mixed masks | – | done |
| REQ-SEQ-240015 | S-SEQ-240202 | Same parameters + seed → same grid; all valid grids equally likely | M05 | golden grid per seed; exhaustive tiny case (e.g. N=3, target 1/2, values {1/4, 1/8, 1/8.}) compares frequencies with `count` | – | done |
| REQ-SEQ-240016 | S-SEQ-240202 | Command applies grid, sets Timing Source to Text Grid, transfers step data per S-SEQ-502; one undo step restores lane incl. Timing Source | M27 | execute, undo, redo; step data positions; I-1 | – | done |
| REQ-SEQ-240017 | S-SEQ-240202, S-SEQ-14 | Unsolvable input: `checkRandomGrid` reports the reason, command leaves lane unchanged, adapter does not record it, Apply disabled | M05,M27,M23 | N too large for 4/1 with ≥1/4 only; no allowed value; target not divisible | – | done |
| REQ-SEQ-130011 | S-SEQ-13, S-SEQ-408 | Lane names and display order round-trip through state and presets; missing fields → empty names/ascending order; invalid order → ascending; no format-version bump | M21,M22 | round-trip; old state; invalid permutation | – | done |
| REQ-SEQ-140021 | S-SEQ-14, S-SEQ-408 | Lane header (number badge, name field, Move Up/Down, drag) re-orders the rows without writing any host parameter; first/last buttons disabled; solo and automation stay with the lane number | M23 | move; solo stays; parameter values unchanged (manual UI check; core/adapter parts covered by REQ-SEQ-240007) | – | done |
| REQ-SEQ-140022 | S-SEQ-1401 | One `DonationUrl` constant; editor and installer use it | M23 | `tests/adapter/DonationTests.cpp`: constant is https; editor and installer read it (no second literal) | — | done |
| REQ-SEQ-140023 | S-SEQ-1401 | Footer `SupportLink` "Support development" present | M23 | editor construct; link component visible with expected text | — | todo |
| REQ-SEQ-140024 | S-SEQ-1401 | Link click opens `DonationUrl` | M23 | model-level: injected opener called once with `donationUrl` | — | done |
| REQ-SEQ-140025 | S-SEQ-1401 | Global bar has About button | M23 | component present | — | todo |
| REQ-SEQ-140026 | S-SEQ-1401 | About opens non-modal closable panel | M23 | panel visible, `isCurrentlyModal()` false, close hides | — | done |
| REQ-SEQ-140027 | S-SEQ-1401 | Panel shows name, version, thank-you text, Donate button | M23 | child components present | — | todo |
| REQ-SEQ-140028 | S-SEQ-1401 | Donate opens `DonationUrl` | M23 | injected opener called once | — | done |
| REQ-SEQ-140029 | S-SEQ-1401 | No modal dialog/popup/timed or counted reminder | M23 | editor open for N timer ticks: no modal component | — | todo |
| REQ-SEQ-140030 | S-SEQ-1401 | Donation UI changes no parameter, document state or output | M23 | state XML and APVTS identical before/after clicks | — | todo |
| REQ-SEQ-140031 | S-SEQ-1401, S-SEQ-17 | Opening the URL never runs on the audio thread | M23 | opener invoked only from message thread (assert) | — | todo |
| REQ-SEQ-250001 | S-SEQ-2502 | Donation link or final output; never blocks or fails install | M24+ | `n/t` (no installer tests, S-SEQ-2501); manual check in release notes | — | todo |
| REQ-SEQ-250002 | S-SEQ-2503 | `ProductImage` on Windows pre-install page and final summary page | M24+ | `n/t`; manual UI check | — | todo |
| REQ-SEQ-250003 | S-SEQ-2502 | Windows `Installer` builds in CI with free-to-use tools; no fee-license acceptance | M24+ | `n/t`; CI run without acceptance step | — | todo |
| REQ-SEQ-250004 | S-SEQ-2501 | ZIP releases replaced (Win/macOS); `PortableArchive` retained; guide published | M24+ | `n/t`; release asset list | — | todo |
| REQ-SEQ-250005 | S-SEQ-2501 | Each `Installer` builds on its platform runner; no local cross-build | M24+ | `n/t`; workflow run | — | todo |
| REQ-SEQ-250006 | S-SEQ-2501 | No installer-specific automated or mandatory manual tests | M24+ | reviewer check | — | todo |
| REQ-SEQ-250008 | S-SEQ-2502 | System-wide install, admin privileges, platform-specific plugin files and destinations | M24+ | `n/t`; manual install check | — | todo |
| REQ-SEQ-250009 | S-SEQ-2502 | macOS installs `VST3`+`AU` together; `PortableArchive` per-user install to `~/.vst3/PHU/` | M24+ | `n/t`; manual check | — | todo |
| REQ-SEQ-250010 | S-SEQ-2502 | Reinstall/upgrade replaces owned files without duplicates or obsolete files | M24+ | `n/t`; upgrade check | — | todo |
| REQ-SEQ-250011 | S-SEQ-2502 | Removal limited to product files/metadata; uninstaller/package manager/documented macOS removal | M24+ | `n/t`; uninstall check | — | todo |
| REQ-SEQ-250013 | S-SEQ-2503 | Bundled VC++ redistributable, verified download, version check, current, terms respected | M24+ | `n/t`; `VerifyInputs.ps1` checks | — | todo |
| REQ-SEQ-250014 | S-SEQ-2503 | Runtime version check; install only if needed; no downgrade/uninstall | M24+ | `n/t`; manual runtime scenarios | — | todo |
| REQ-SEQ-250015 | S-SEQ-2503 | Pre-install page (plugin, destination, dependency status, Install/Cancel); decline cancels; final summary | M24+ | `n/t`; manual UI check | — | todo |
| REQ-SEQ-250017 | S-SEQ-2503 | Dependency failures and reboot reported; no false usable claim | M24+ | `n/t`; manual failure check | — | todo |
| REQ-SEQ-250018 | S-SEQ-2503 | Linux DEB/RPM dependency metadata; Debian stable/Ubuntu LTS/Fedora baselines, both arches | M24+ | `n/t`; package install on baselines | — | todo |
| REQ-SEQ-250019 | S-SEQ-2503 | Unsigned installers; SmartScreen/Gatekeeper documented; no warning-free promise | M24+ | reviewer check of release notes | — | todo |
| REQ-SEQ-250020 | S-SEQ-2504 | No legacy auto-detect/removal; manual removal documented; duplicate warning | M24+ | reviewer check of release notes | — | todo |
| REQ-SEQ-250021 | S-SEQ-2504 | Asset naming identifies product/version/OS/arch/format; rejects bad version mappings | M24+ | `n/t`; packaging input rejection check | — | todo |
| REQ-SEQ-250022 | S-SEQ-2504 | Packaging/publication fails on missing assets or failed commands | M24+ | `n/t`; packaging failure check | — | todo |
| REQ-SEQ-250023 | S-SEQ-2501 | `Installer` exists for every release target | M24+ | `n/t` (no installer tests, S-SEQ-2501); release asset list | — | todo |
| REQ-SEQ-250024 | S-SEQ-2501 | Packaging reusable across PHU plugins; product data separated | M24+ | reviewer check | — | todo |
| REQ-SEQ-250025 | S-SEQ-2501 | Release workflow builds and publishes every `Installer` | M24+ | `n/t`; release workflow run | — | todo |
| REQ-SEQ-250026 | S-SEQ-2502 | Windows destination resolved through the OS | M24+ | `n/t`; manual install check | — | todo |
| REQ-SEQ-250027 | S-SEQ-2502 | Windows destination has no hard-coded drive letter | M24+ | reviewer check | — | todo |
| REQ-SEQ-250028 | S-SEQ-2502 | Windows installer format | M24+ | `n/t`; release asset list | — | todo |
| REQ-SEQ-250029 | S-SEQ-2502 | macOS installer format | M24+ | `n/t`; release asset list | — | todo |
| REQ-SEQ-250030 | S-SEQ-2502 | Linux DEB installer coverage | M24+ | `n/t`; release asset list | — | todo |
| REQ-SEQ-250031 | S-SEQ-2502 | Linux RPM installer coverage | M24+ | `n/t`; release asset list | — | todo |
