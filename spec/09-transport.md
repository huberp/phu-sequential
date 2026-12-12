# ARP Plugin Specification v2 - Transport and Synchronization

## 10. Transport and Synchronization

The sequencer runs host-synchronized. The sequencer follows start and stop of the host transport. On transport stop, all lanes stop immediately, and all sounding notes receive Note-Offs. Without a running host transport, all lanes are silent; the plugin has no internal clock as a fallback. The sources (chord and channel notes) always reflect the live held-note state. Only latch memory is cleared at transport stop (Section 4.6).

### 10.1 Project-Referenced Lane Phase

The project origin is host PPQ beat zero. The step position of a lane is `(playhead beats - lane phase offset) mod loop length`, in beats.

- `REQ-TRANSPORT-01`: At every transport start, each lane MUST initialize its phase offset to the project origin, including starts while bypassed.
- `REQ-TRANSPORT-02`: At transport start, each lane MUST derive its step position from the host playhead using the position formula.
- `REQ-TRANSPORT-03`: After transport start, each lane MUST begin step processing at its first effective step start at or after the later of the playhead and beat zero.
- `REQ-TRANSPORT-04`: A lane MUST NOT generate a partial note for a step whose effective start precedes the transport-start playhead.
- `REQ-TRANSPORT-05`: For identical host musical positions, tempo changes and timestamped MIDI input, lane output timing MUST be independent of host buffer boundaries.
- `REQ-TRANSPORT-06`: A bar boundary MUST NOT restart a lane's cycle.
- `REQ-TRANSPORT-07`: During playback, each lane MUST retain its phase offset except for re-anchoring under Section 5.4 or an input-triggered restart under Section 4.9.
- `REQ-TRANSPORT-08`: At an eligible step start after transport start, a lane MUST use its live held-note source under Sections 4.4 and 4.6.

An effective step start includes the swing defined in Section 5.1. Eligibility for note generation depends on the step settings in Section 6.

Example: a four-step lane with straight `1/16` timing has step 1 at beats `0`, `1`, `2`, and subsequent integer beats. Starting at beat `63.988` leaves the next step 1 at beat `64`, regardless of its sample offset in the buffer.

Example (non-normative illustration, for human intuition only): the buffer begins before an enabled step at the musical downbeat. Input arrives at that step's output sample.

```text
Buffer starts                         Musical downbeat
|-------------------------------------|
                                      Process input, then trigger step
```

The buffer boundary is not the pattern origin. This illustration does not define additional timing or input-quantization rules.

Example: a three-step lane with straight `1/16` timing has step 1 at beats `0`, `0.75`, `1.5`, and subsequent multiples of `0.75`. Starting at beat `64` enters the lane's existing cycle rather than making beat `64` a new step 1.

### 10.2 Pre-Roll

Pre-roll is playback at negative host PPQ positions.

- `REQ-TRANSPORT-09`: During pre-roll, the plugin MUST process input.
- `REQ-TRANSPORT-10`: During pre-roll, lanes MUST NOT consume or generate steps.

### 10.3 Input Rendezvous

A restart point is a lane's first effective step start selected by `REQ-TRANSPORT-03`, or a resynchronization point whose playhead coincides with an effective step start. Resynchronization points include host loop wraps, locate/discontinuity, bypass resume and requested resync.

If an unmuted lane has no selected source after processing input at that sample, it waits exactly one sample before consuming that step. Input at that following sample is processed before the trigger. If there is still no source, latch memory is used if present; otherwise the step is consumed silently, and input arriving later follows Sections 4.4 and 4.5. Latch memory does not suppress the wait, so a chord that the host delivers one sample late at a loop wrap replaces the previous loop's chord. The Note-On is emitted at the following sample, never backdated. The lane phase and subsequent step positions remain anchored to the original grid. The gate retains its original beat deadline, except that its Note-Off must not precede the deferred onset (a sub-sample gate ends at the onset). Ordinary steps and resync points that fall between steps do not get a rendezvous. It survives block/chunk boundaries, including a one-sample block; zero-sample blocks consume no rendezvous time.

### 10.4 Running Transport

Since positions and note lengths are defined in beats, tempo changes take effect automatically and immediately on step positions and on the Note-Off times of notes already sounding. Any playhead discontinuity while the transport keeps running (a backward move, or a forward jump beyond one buffer, for example a host loop wrap or locate) sends Note-Offs for all sounding notes, applies all pending changes (Sections 4.4, 11), and re-derives the lane position from the playhead. Events are sent with sample-accurate offsets within the buffer.
