# src — JUCE plugin adapter

**Namespace**: `phu::plugin`

## What exists today

| File | Purpose | Status |
|------|---------|--------|
| `PluginProcessor.h/.cpp` | JUCE `AudioProcessor` subclass: host transport, MIDI I/O, state serialization, editor creation. | **Core only** (#12 stub) |
| `BlockEngine.h/.cpp` | Host transport → core calls (start/stop reset, loop-wrap chunking D-SEQ-59); `processPluginBlock` = one full plugin block. | Implemented |
| `HostTrace.h/.cpp` | M28 opt-in host trace recorder/writer/parser (`-DPHU_ENABLE_HOST_TRACE=ON`, D-SEQ-61). | Implemented |
| `PluginEditor.h/.cpp`, `editor/*` | M23 editor (#15): global bar, 8 lane rows, control strips, step display, text grid, color picker; all geometry in `editor/EditorLayout.h`. | Implemented |

## What is planned

- **#13**: Parameter system (IDs, layout, readers), configuration builder
- **#14**: Pattern store (document, TripleBuffer<PatternSnapshot>, preset/state serialization)
- **#16**: Factory presets

## Rules

- **JUCE Adapter Only**: `src/` is the only place JUCE headers are allowed
- Uses `phu::plugin` namespace for all plugin-specific types
- Bridges JUCE I/O to `phu::arpeggiator::SequencerCore` (portable core)
- No core sequencing logic; core lives in `lib/`
- Real-time safe: `processBlock` calls `SequencerCore::processBlock`, which preallocates and never locks

## Key types

- `SequencerCore`: the real-time sequencer (from `lib/arpeggiator`)
- `BlockInput`, `BlockOutput`, `BlockResult`: portable block I/O (from `lib/arpeggiator`)
- JUCE: `juce::AudioProcessor`, `juce::MidiBuffer`, `juce::AudioBuffer<float>`

**See** [docs/architecture/06-juce-adapter.md](../docs/architecture/06-juce-adapter.md) (sections `S-SEQ-1000601`–`S-SEQ-1000608`), [spec/README.md](../spec/README.md) (S-SEQ-6–S-SEQ-14) for architecture and feature roadmap.
