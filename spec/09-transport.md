# ARP Plugin Specification v2 - Transport and Synchronization

## S-SEQ-10: Transport and Synchronization

The sequencer runs host-synchronized. The sequencer follows start and stop of the host transport. On transport stop, all lanes stop immediately, and all sounding notes receive Note-Offs. Without a running host transport, all lanes are silent; the plugin has no internal clock as a fallback. The sources (chord and channel notes) always reflect the live held-note state. Only latch memory is cleared at transport stop (S-SEQ-406).

### S-SEQ-1001: Project-Referenced Lane Phase

The project origin is host PPQ beat zero. The step position of a lane is `(playhead beats - lane phase offset) mod loop length`, in beats.

- `REQ-SEQ-900001`: At every transport start, each lane MUST initialize its phase offset to the project origin, including starts while bypassed.
- `REQ-SEQ-900002`: At transport start, each lane MUST derive its step position from the host playhead using the position formula.
- `REQ-SEQ-900003`: After transport start, each lane MUST begin step processing at its first effective step start at or after the later of the playhead and beat zero.
- `REQ-SEQ-900004`: A lane MUST NOT generate a partial note for a step whose effective start precedes the transport-start playhead.
- `REQ-SEQ-900005`: For identical host musical positions, tempo changes and timestamped MIDI input, lane output timing MUST be independent of host buffer boundaries.
- `REQ-SEQ-900006`: A bar boundary MUST NOT restart a lane's cycle.
- `REQ-SEQ-900007`: During playback, each lane MUST retain its phase offset except for re-anchoring under S-SEQ-504 or an input-triggered restart under S-SEQ-409.
- `REQ-SEQ-900008`: At an eligible step start after transport start, a lane MUST use its live held-note source under S-SEQ-404 and 4.6.

An effective step start includes the swing defined in S-SEQ-501. Eligibility for note generation depends on the step settings in S-SEQ-6.

Example: a four-step lane with straight `1/16` timing has step 1 at beats `0`, `1`, `2`, and subsequent integer beats. Starting at beat `63.988` leaves the next step 1 at beat `64`, regardless of its sample offset in the buffer.

Example (non-normative illustration, for human intuition only): the buffer begins before an enabled step at the musical downbeat. Input arrives at that step's output sample.

```text
Buffer starts                         Musical downbeat
|-------------------------------------|
                                      Process input, then trigger step
```

The buffer boundary is not the pattern origin. This illustration does not define additional timing or input-quantization rules.

Example: a three-step lane with straight `1/16` timing has step 1 at beats `0`, `0.75`, `1.5`, and subsequent multiples of `0.75`. Starting at beat `64` enters the lane's existing cycle rather than making beat `64` a new step 1.

### S-SEQ-1002: Pre-Roll

Pre-roll is playback at negative host PPQ positions.

- `REQ-SEQ-900009`: During pre-roll, the plugin MUST process input.
- `REQ-SEQ-900010`: During pre-roll, lanes MUST NOT consume or generate steps.

### S-SEQ-1003: Input Rendezvous

A restart point is a lane's first effective step start selected by `REQ-SEQ-900003`, or a resynchronization point whose playhead coincides with an effective step start. Resynchronization points include host loop wraps, locate/discontinuity, bypass resume and requested resync.

If an unmuted lane has no selected source after processing input at that sample, it waits exactly one sample before consuming that step. Input at that following sample is processed before the trigger. If there is still no source, latch memory is used if present; otherwise the step is consumed silently, and input arriving later follows S-SEQ-404 and 4.5. Latch memory does not suppress the wait, so a chord that the host delivers one sample late at a loop wrap replaces the previous loop's chord. The Note-On is emitted at the following sample, never backdated. The lane phase and subsequent step positions remain anchored to the original grid. The gate retains its original beat deadline, except that its Note-Off must not precede the deferred onset (a sub-sample gate ends at the onset). Ordinary steps and resync points that fall between steps do not get a rendezvous. It survives block/chunk boundaries, including a one-sample block; zero-sample blocks consume no rendezvous time.

### S-SEQ-1004: Running Transport

Since positions and note lengths are defined in beats, tempo changes take effect automatically and immediately on step positions and on the Note-Off times of notes already sounding. Any playhead discontinuity while the transport keeps running (a backward move, or a forward jump beyond one buffer, for example a host loop wrap or locate) sends Note-Offs for all sounding notes, applies all pending changes (S-SEQ-404, 11), and re-derives the lane position from the playhead. Events are sent with sample-accurate offsets within the buffer.
