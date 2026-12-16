# ARP Plugin Specification v2 - Sequencer Lanes

## S-SEQ-4: Sequencer Lanes

The plugin has exactly 8 sequencer lanes. Each lane is independently configurable. Each lane has a mute switch and a solo switch (S-SEQ-407). Each lane has a lane color chosen with a color picker (S-SEQ-14). The lane color is purely visual and has no effect on MIDI processing. Each lane uses exactly one input mode.

### S-SEQ-401: Non-Exclusivity

Input sources are not exclusive. Multiple lanes may follow the same index or the same channel. Two lanes may follow the lowest chord note at the same time.

### S-SEQ-402: Chord-Follow Mode

The user sets a follow index in the range 0 to 15. The lane follows the chord note at this index. If the index is greater than or equal to the current chord size, the lane is silent. The lane plays again as soon as the chord contains enough notes. The lane is also silent while the chord is empty.

If a chord note is released while the chord still contains other notes, the sorting (S-SEQ-304) shifts: the follow index may then point to a different, still-held note. This is a pitch change, not a release – the lane switches to the new note, quantized to the next step start (S-SEQ-404). An immediate stop occurs only when the source becomes completely empty (chord empty or index outside the chord size).

### S-SEQ-403: Channel Mode

The user selects a MIDI channel from 1 to 16. The lane follows the most recently played note on this channel. The note is effective only while it is held. There is no note stack: when the followed note is released, the lane stops immediately if Latch is off (S-SEQ-406, 9.2), even if older notes on this channel are still held. Before the first note on the channel, the lane is silent.

### S-SEQ-404: Adoption of New Input

A pitch change of the input (new note or re-sorting according to S-SEQ-402) is adopted only at the next step start of the respective lane. A running step plays its note until its scheduled end. A release of the source (the source no longer delivers a note) takes precedence over this quantization and stops the lane immediately according to S-SEQ-902.

The sole exception is the input rendezvous defined in S-SEQ-1003.

### S-SEQ-405: Position During Silence

Lanes are always free-running. Silence means: the lane's source delivers no note (chord empty, index outside the chord size, or no note held on the channel). The step position continues during silence; on resumption the lane continues at the advanced position (S-SEQ-10). Chord changes while notes are held (legato transitions and re-sortings) affect the position only through a RestartMode other than `Never` (S-SEQ-409). Mute is not silence in this sense: the step position continues during mute. A lane with RestartMode `Never` has no reset-on-input behavior.

Waiting for input is limited to the restart points defined in S-SEQ-1003.

### S-SEQ-406: Latch Mode

Each lane has a switchable latch parameter. Latch off: the lane stops according to S-SEQ-902 when the input note is released. Latch on: when the input note is released, the lane continues on the most recently followed note. With latch on, each newly played note of the source updates the followed note at the next step start. Latch on ends through transport stop, mute, bypass (S-SEQ-21), or switching latch off. When latch ends, all sounding notes of the lane immediately receive Note-Offs, and the latched note (latch memory) is cleared. Mute and transport stop clear the latch memory; the Latch parameter itself stays unchanged. After un-mute or the next transport start, the lane plays only if its source currently has a held note (the live held-note state, S-SEQ-10); the latch memory is not restored. The latch parameter is automatable.

### S-SEQ-407: Solo

Solo is a temporary per-instance UI state, not an automatable parameter and not saved in plugin or preset state. A normal solo click toggles that lane in or out of the solo set; any number of lanes may be soloed. While the set is non-empty, every lane outside it is effectively muted. Shift-clicking a lane replaces the solo set with that lane alone, even if it was already the only soloed lane.

Solo never changes a lane's Mute parameter. A lane is effectively muted when its Mute parameter is on, or when at least one lane is soloed and it is not in the solo set. Clearing the last solo therefore restores the lanes' existing Mute settings.

### S-SEQ-408: Lane Identity, Name and Display Order

Each lane has a fixed identity, its lane number 1 to 8. The identity determines the lane's host parameters (S-SEQ-12), its processing, voices and solo state. It never changes.

Each lane has a user-editable name of 0 to 24 characters (default: empty; the UI then shows "Lane N", N being the lane number). The name is non-automatable plugin state (S-SEQ-13) and part of `LaneState` (S-SEQ-22).

The editor shows the lanes in a user-defined display order, a permutation of the lane numbers (default: ascending). The user changes it by moving a lane up or down, or by dragging the lane header (S-SEQ-14). Changing the display order changes only where a lane is shown: parameters and their host automation, processing order, sounding voices, solo state and lane color stay with the lane identity, so a move is glitch-free and never writes a host parameter. The display order is plugin state and part of presets (S-SEQ-13). Lane copy/paste (S-SEQ-240205) and lane commands address lanes by lane number, not by display position.

### S-SEQ-409: Lane Restart

Each lane has an automatable RestartMode parameter and an automatable RestartQuantize parameter. A restart moves the lane to step 1 at the RestartQuantize boundary. Transport-start positioning is defined separately in S-SEQ-1001.

RestartMode values:

| Value | Trigger |
| --- | --- |
| `Never` | No restart by input. This is the default. |
| `ChordChange` | The sorted set of held source notes changes in any way. |
| `LaneNoteChange` | The note that the lane selects from its source changes (S-SEQ-402, S-SEQ-403). |
| `FirstNote` | A note arrives while the lane's source delivers no note. |

RestartQuantize values: `Immediate`, `NextStep`. The default is `NextStep`.

- REQ-SEQ-40001: A lane with RestartMode `Never` MUST NOT change its step position because of input.
- REQ-SEQ-40002: A lane with RestartMode `ChordChange` MUST restart when the sorted set of held source notes changes.
- REQ-SEQ-40003: A lane with RestartMode `LaneNoteChange` MUST restart when the selected note changes, and MUST NOT restart when another chord note changes.
- REQ-SEQ-40004: A lane with RestartMode `FirstNote` MUST restart when a note arrives while the source is empty, and MUST NOT restart while the source delivers a note.
- REQ-SEQ-40005: A restart MUST wait for the next RestartQuantize boundary, except for `Immediate`.
- REQ-SEQ-40006: A restart MUST send Note-Offs for all sounding notes of the lane according to S-SEQ-902.
- REQ-SEQ-40007: A restart MUST NOT retrigger a step that the startup rendezvous (S-SEQ-10) already consumed.
- REQ-SEQ-40008: Multiple triggers before one boundary MUST produce one restart.
- REQ-SEQ-40009: Step 1 of a restart MUST play the note that the lane selects from its source at the boundary.
- REQ-SEQ-40010: A restart MUST keep the latch memory (S-SEQ-406).
- REQ-SEQ-40011: The RestartQuantize boundary MUST NOT depend on the transport state.
- REQ-SEQ-40012: With Latch on and the source empty, a key press MUST count as a `FirstNote` trigger.

Excluded RestartMode values (not valid; reserved for a future version):

| Value | Status | Reason |
| --- | --- | --- |
| `EveryNoteOn` | Not valid. Skipped in this version. A candidate for a future version. | Overlaps with `ChordChange`. Differs only for a repeated Note-On of an already held pitch. Fast playing causes frequent restarts. Defined as a restart on every Note-On of the lane's source, including repeats of a held pitch. |
| `NoteOff` | Not valid. | Restart on release conflicts with Latch (S-SEQ-406). |
| Global restart setting | Not valid. | Lanes are independent (S-SEQ-401). |

Excluded RestartQuantize and target options:

| Value | Status | Reason |
| --- | --- | --- |
| `NextBeat` | Not valid. Skipped in this version. A candidate for a future version. | Deliberate simplification. `Immediate` and `NextStep` cover the use cases without a bar or beat grid. |
| `NextBar` | Not valid. Skipped in this version. A candidate for a future version. | Deliberate simplification. A bar boundary needs the host time signature, which the core does not receive. |
| Restart target step other than step 1 | Not valid. | Not required in this version. |

A loader MUST treat a not valid RestartQuantize value as `NextStep`. The indices 2 (`NextBeat`) and 3 (`NextBar`) are reserved for these values.

A loader MUST treat a not valid RestartMode value as `Never` (S-SEQ-13). The not valid values are not reused for a different meaning.
