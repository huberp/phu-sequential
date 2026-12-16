# tests — Catch2 v3 test suite

**Namespace**: `phu::test`, `phu::arpeggiator::test`

## Layout & naming

| Item | Pattern |
|------|---------|
| Test files | `core/<Module>Tests.cpp` (e.g., `HeldNoteTrackerTests.cpp`) |
| Catch2 tags | `[Mxx][REQ-SEQ-NN][domain]` (e.g., `[M07][REQ-SEQ-30101][midi]`) |
| Support | `support/AllocationGuard.h`, `support/ScenarioRunner.h` |

- `Mxx`: Module ID (e.g., `M07` = HeldNoteTracker)
- `REQ-SEQ-NN`: Requirement anchor; `NN` = section × 10000 + subsection × 100 + item number; trace via [spec/README.md](../spec/README.md) (split by section)

## Support utilities

**AllocationGuard**: Verifies zero heap allocations (REQ-SEQ-170001; real-time safety). Replaces `operator new/delete` with counters.
```cpp
phu::test::AllocationGuard guard;
scenarioRunner.runChunk(input);
REQUIRE(guard.allocationCount() == 0);
```

**ScenarioRunner**: Drives `SequencerCore` across chunks, accumulates absolute-sample MIDI log, enforces Guaranteed Note-Off (S-SEQ-903).
```cpp
phu::arpeggiator::test::ScenarioRunner runner(config);
runner.runChunk(input);
REQUIRE(runner.allNotesClosed());
```

**Host-trace replay** (`adapter/HostTraceTests.cpp`, M28): hidden test `[.host-trace-replay]` replays a DAW trace given in env `PHU_HOST_TRACE_FILE` and writes `<trace>.report.txt` (see root `README.md`).

**Captured startup regressions** (`[host-trace-regression]`, D-SEQ-70): the two original 2026-12-12 captures are checked in under `fixtures/host-traces/`, with only a descriptive line-2 comment added to identify each capture and its consuming test. Recorded state, timing and MIDI data are unchanged. The `173246` take has a 191-sample startup lead-in; the `174440` take was recorded with channel latency compensation disabled and has a 260-sample lead-in. CMake copies both into the test build directory; replay needs no DAW, environment variable or user-specific path and runs in the default suite.

The saved state enables only the first of four straight sixteenth steps on lane 2, gate 80%, incoming velocity, pitch 62 on channel 1. The test independently enumerates integer-PPQ onsets from beat 64 and gate ends 0.2 beats later, mapping them into the recorded host blocks. The takes contain 44 and 41 expected notes respectively. Exact per-block MIDI comparison covers every onset, release, velocity and channel, including the reported phrase boundaries at PPQ 64, 80 and 96; it also rejects extra output. Recorded `O` lines preserve evidence of the original defect and are not the correctness oracle.

The D-SEQ-70 implementation passes both regressions. Do not mark them expected-to-fail or replace their expectations with the recorded defective output. Core coverage additionally exercises boundary selection, swing, nonuniform grids, non-bar-dividing cycles, input restarts and cross-call rendezvous; partition scenarios compare exact onsets and gate ends across sample rates, tempos and buffer sizes.

## Adding a test file

1. Create `tests/core/<ModuleName>Tests.cpp`
2. Register in `tests/CMakeLists.txt` target `SequentialCoreTests`
3. Include: `#include <catch2/catch_test_macros.hpp>` + module header
4. Tag tests: `TEST_CASE("...", "[Mxx][REQ-SEQ-NN]")` 
5. Build & run: `cmake --build --preset linux-x64-vst3-release-build --target SequentialCoreTests && ctest --test-dir build/linux-x64-vst3-release`

## Catch2 string_view rule

**Problem**: MSVC Catch2 v3 declares `StringMaker<std::string_view>` but doesn't link `convert()`, causing `LNK2019` on assertions that stringify `std::string_view`.

**Fix**: Wrap in `static_cast<std::string>`:
```cpp
std::string_view sv = "text";
CHECK(static_cast<std::string>(sv) == std::string{"text"});  // ✓ OK
```

**Enforced** by `scripts/check_catch2_string_view.cmake` (configure-time scan). See `.github/instructions/cpp.instructions.md` item 11–13.
