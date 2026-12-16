# phu-sequential — Architecture — 12-spec-ambiguities.md

## S-SEQ-1000012: Spec ambiguities

Every gap, ambiguity or contradiction found in `spec/arp-spec.md` while designing. Each lists the decision taken here — **all provisional** until confirmed or corrected in the spec.

| ID | Spec | Ambiguity / gap | Provisional decision |
|---|---|---|---|
| A-1 | S-SEQ-501 | "Swing shifts … backward": spec says backward; conventional swing delays; "may extend into the following step" fits a delay better. | Doc follows spec — even 1-based steps start `len·swing/200` earlier — owner to confirm (D-SEQ-4) |
| A-2 | S-SEQ-501 | With an odd step count, the loop's last step and the next loop's step 1 are adjacent unswung steps; not stated explicitly. | Swing depends on the index within the loop only (counting restarts, S-SEQ-501) — M03 rules |
| A-3 | S-SEQ-504, S-SEQ-502, S-SEQ-20 | "Default velocity values" of the step modes are not given. | By Step 100, Delta 0, Relative 100 % — D-SEQ-5 |
| A-4 | S-SEQ-701 | Relative mode "divided by 100": rounding of non-integer results unspecified. | Round half up — D-SEQ-6 |
| A-5 | S-SEQ-501, S-SEQ-6, S-SEQ-701 | Whether gate/swing/relative percentages are integer or fractional. | Integer percent — D-SEQ-7 |
| A-6 | S-SEQ-502, S-SEQ-503 | Whitespace, case of `t`, leading zeros, empty entries, empty text: validity not stated. | Grammar of D-SEQ-8; empty text invalid |
| A-7 | S-SEQ-502, S-SEQ-20 | Initial text-grid content is not specified; behavior of Timing Source = Text Grid when no valid grid was ever entered is undefined. | Empty text, no applied grid, lane silent, no step-data discard — D-SEQ-9 |
| A-8 | S-SEQ-503, S-SEQ-13 | Whether an invalid (unapplied) text is persisted, and whether the applied grid is persisted separately. | Store both the typed text and the applied grid — D-SEQ-9, D-SEQ-34 |
| A-9 | S-SEQ-504, S-SEQ-11 | Only "step count, grid, Timing Source" are quantized; base timing and subdivision changes are not mentioned. | They are grid changes (next step start + re-anchoring) — D-SEQ-10 |
| A-10 | S-SEQ-504 | "Current step index is kept modulo the new step count, and the new loop starts at that step start" is ambiguous (does the new loop start at step 0 or at index k'?). | `k' = k mod newCount` plays at the commit point; phase offset set so that k' starts there (loop index 0) — D-SEQ-11 |
| A-11 | S-SEQ-501, S-SEQ-11 | "Next step start" under swing: grid start or swung start? | The effective (swung) start: commits and trigger both happen there — D-SEQ-12 |
| A-12 | S-SEQ-402, S-SEQ-404 | A source appearing mid-step (silence → note) — start immediately or at the next step? | Next step trigger only — D-SEQ-13 |
| A-13 | — | Ordering of simultaneous events (Note-Off/Note-On at the same sample, input vs generated) is unspecified. | S-SEQ-503 rules — D-SEQ-14 |
| A-14 | S-SEQ-10, S-SEQ-303 | "All sounding notes receive Note-Offs" at transport stop / discontinuity: includes passed-through notes? Doing so cuts notes of keys that are still held. | All voices including pass-through; tracking cleared, the later input Note-Off is suppressed (no double Note-Off); a still-held key stays silent until re-pressed — D-SEQ-17 |
| A-15 | S-SEQ-11, S-SEQ-10 | What happens to pending (quantized) changes at transport stop, and when changes take effect while stopped. (Open point of #2.) | Commit at stop without re-anchoring; apply immediately while stopped — D-SEQ-18 |
| A-16 | S-SEQ-10 | Discontinuity "applies all pending changes": with or without re-anchoring? | Without; position re-derived from the playhead with the existing phase offset — D-SEQ-19 |
| A-17 | S-SEQ-10 | Plugin instantiated / resumed while the host is already playing; host without PPQ or tempo. | First playing block = transport start; missing PPQ/tempo = not playing — D-SEQ-20 |
| A-18 | S-SEQ-10 | "Forward jump beyond one buffer": tolerance for jitter / rounding not specified. | ≤ 1 sample backward and ≤ block length forward are continuous — D-SEQ-16 |
| A-19 | S-SEQ-11, S-SEQ-12 | Granularity of parameter changes within a block (sample-accurate automation?). | Once per block at offset 0 — D-SEQ-21 |
| A-20 | S-SEQ-406, S-SEQ-703 | When latch memory is updated ("at the next step start" vs at note-on), and whether it survives a follow-selector change. | Updated at event time, survives selector changes, adoption still at next trigger — D-SEQ-22 |
| A-21 | S-SEQ-404, S-SEQ-11 | Selector change (input mode/index/channel) committing to an empty source: release or keep sounding? | Release at that step start if latch off — D-SEQ-23 |
| A-22 | S-SEQ-302, S-SEQ-11 | Timing of a Chord Input Channel change is not listed in S-SEQ-11. | Immediate (block start) — D-SEQ-24 |
| A-23 | S-SEQ-303 | Consume "follow channels of the channel-mode lanes": muted lanes? pending input-mode changes? | Current parameter values, muted included — D-SEQ-25 |
| A-24 | S-SEQ-901, S-SEQ-303 | Note-Off velocity for passed-through notes (original release velocity or 0)? Output of incoming Note-On velocity 0. | Always 0; Note-On v=0 emitted as Note-Off — D-SEQ-26 |
| A-25 | S-SEQ-21 | Notes held across bypass exit: their later Note-Offs — pass or drop? Is held-note/transport tracking active during bypass? Transport start during bypass: reset to step 1? | Tracking continues; held raw notes adopted as pass-through voices; start during bypass anchors the phase — D-SEQ-27 |
| A-26 | S-SEQ-21, S-SEQ-13 | Whether host bypass is a parameter and whether it is stored. | JUCE bypass parameter, not stored — D-SEQ-28 |
| A-27 | S-SEQ-901, S-SEQ-904 | Order of retrigger Note-Off vs voice-limit eviction when both occur. | Retrigger first, then eviction if still at limit — D-SEQ-29 |
| A-28 | S-SEQ-403, S-SEQ-20 | Default Follow Channel not specified. | 1 — D-SEQ-33 |
| A-29 | S-SEQ-2, S-SEQ-15 | VST3 has no MIDI-effect category; AU not mentioned. | "Fx\|Tools"; AU MIDI processor optional on macOS — D-SEQ-39 |
| A-30 | S-SEQ-6 | Extremely short notes (gate 1 % of 1/64 triplet at high tempo) can start and end on the same sample. | Note-On then Note-Off at the same offset — D-SEQ-40 |
| A-31 | S-SEQ-301 | Whether CC64 is evaluated on channels not followed by any lane. | Per channel on all 16 channels — D-SEQ-41 |
| A-32 | S-SEQ-903 | Notes sounding when the host calls prepare/reset (sample-rate change) — S-SEQ-903 "under all conditions". | Flush at offset 0 of the next block — D-SEQ-44 |
| A-33 | S-SEQ-13 | Fallback for a rejected *preset* (newer/corrupt) — S-SEQ-13 only says "loaders … fall back to a safe default state". | Same as state: default state — D-SEQ-47 |
| A-34 | S-SEQ-406, S-SEQ-903, S-SEQ-11 | Mute "takes effect immediately": does it cut sounding notes or let them finish? | Cut immediately (Note-Offs) — D-SEQ-48 |
| A-35 | S-SEQ-301, S-SEQ-303 | Repeated Note-On on an already held input key: how Note-Offs pair for pass-through. | One entry per key; first release ends it — D-SEQ-49 |
| A-36 | S-SEQ-504, S-SEQ-502 | Step-data "discard" when the effective step count decreases and increases again before a step start (fast automation); whether switching to a text grid with fewer entries discards; races with concurrent UI edits. | Discard happens only on committed decreases (also for source switches), in the core at commit; revisioned hand-off so an increase never restores discarded data and a later UI edit is never lost — D-SEQ-32 |
| A-37 | S-SEQ-303, S-SEQ-17 | SysEx and other non-channel events are not listed among non-note events; Thru/Consume wording covers notes only. | All non-note events pass unchanged at their original offsets, outside the core (never subject to core capacity); Thru/Consume do not apply; extreme-volume host-output limits per A-44 — D-SEQ-31 |
| A-38 | S-SEQ-17 | Behavior on event-capacity overflow is unspecified. | Input to the core is never dropped (D-SEQ-51); core output is partitioned so nothing is refused (D-SEQ-30); host output partition keeps 2048 Note-Off slots so generated Note-Offs are never dropped; residual drops of raw/Note-On events listed in A-44; drops counted — D-SEQ-30, D-SEQ-45 |
| A-39 | S-SEQ-14 | Editor default/min/max size and the minimum step width value are not given. (Open point of #2.) | D-SEQ-36, D-SEQ-37 |
| A-40 | S-SEQ-14 | Display of a lane whose active Text Grid has no valid grid. | Placeholder "no grid", zero width — D-SEQ-9, S-SEQ-1000605 |
| A-41 | S-SEQ-11, S-SEQ-501 | "Swing changes affect newly triggered notes", but a backward shift needs the swing value before the step's nominal start. | Sampled when the preceding step start schedules the swung step — D-SEQ-50 |
| A-42 | S-SEQ-17 | Zero-sample host blocks (and events delivered in them) are unspecified. | Nothing emitted, state unchanged, events accumulated across consecutive zero-sample blocks and delivered at offset 0 of the next non-empty block; release-class events never dropped, non-release events beyond 8192 entries / 64 KiB evicted or refused (counted) — D-SEQ-53 |
| A-43 | S-SEQ-17 | S-SEQ-17 forbids allocation on the audio thread, but the host-owned output `juce::MidiBuffer` (a `juce::Array`) cannot be pre-sized by the plugin; its existing storage may be smaller than the output. | **Known deviation**: the host buffer is grown once, on the audio thread, to the scratch capacity when needed (in practice once per host buffer object), counted in `hostOutputGrowthCount`; the alternative (truncate, risking dropped Note-Offs) is rejected. Owner to confirm or choose truncation — D-SEQ-54 |
| A-44 | S-SEQ-17, S-SEQ-903 | Even with partitioned capacity, a host block with > ≈ 114 k output events cannot be fully delivered. | Generated Note-Offs are never dropped. Can be dropped (counted): raw release input beyond (2^20 − 18 432)/9 = 114 460 events; raw other events and Note-Ons beyond (2^20 − 18 864)/9 = 114 412 events (fewer with large SysEx); a dropped Note-On's Note-Off is suppressed but the core still counts the silent voice toward voice limits until it ends; deferred non-release events per A-42. Owner to confirm the thresholds — D-SEQ-45 |
| A-45 | S-SEQ-2201, S-SEQ-12 | `LaneState` is "sole source of truth" yet automatable parameters live in the host. | Host parameters stay authoritative; `LaneState` is a snapshot and applying it writes through APVTS (D-SEQ-55). |
| A-46 | S-SEQ-2408 | Registry shown as `getInstance()` singleton. | Adapter-owned instance instead (D-SEQ-56); API otherwise as spec. |
| A-47 | S-SEQ-23, S-SEQ-13 | Interaction of undo history with state/preset load and with host automation of lane parameters is unspecified. | History cleared on state/preset load; host automation is not recorded as commands; only editor edits are. Owner decision pending. |
| A-48 | S-SEQ-240205, S-SEQ-2201 | Whether Paste restores the target's lane colour and whether mute/latch/solo are pasted. | Decided (D-SEQ-64): everything in `LaneState` is pasted except colour; solo is outside `LaneState` and not pasted. Clipboard is session-local. |
| A-49 | S-SEQ-408, S-SEQ-13 | Whether reordering swaps lane contents or only the display, and how it relates to automation. | Decided (D-SEQ-65): display order only; names/order saved in state and presets; processing order is by lane number. |

---

*End of document.*
