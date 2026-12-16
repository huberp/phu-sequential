# ARP Plugin Specification v2 - Lane Commands

## S-SEQ-24: Lane Commands

### S-SEQ-2401: Overview

Lane commands are specific `LaneCommand` implementations (S-SEQ-23) that perform operations on individual lanes. Each command modifies lane state and supports undo/redo through the command infrastructure.

### S-SEQ-2402: Command Categories

Lane commands are organized into the following categories:

#### S-SEQ-240201: Step Manipulation Commands

| Command | Description | Parameters |
|---------|-------------|------------|
| ReverseStepsCommand | Reverses the order of all steps in the lane | None |
| RotateStepsCommand | Rotates steps left or right by N positions | rotation amount (int) |
| InvertStepsCommand | Flips the on/off state of all steps | None |

#### S-SEQ-240202: Pattern Generation Commands

| Command | Description | Parameters |
|---------|-------------|------------|
| FillRandomCommand | Fills lane with random step states | probability (0-100%), seed (int) |
| ArithmeticSequenceCommand | Generates step values using arithmetic progression | start value, common difference, step count |
| EuclideanPatternCommand | Generates steps using Euclidean algorithm | hits, steps, rotation |
| RandomGridCommand | Generates a random text grid of a given total length and entry count | target length, entry count, allowed note values, seed (int) |

`FillRandomCommand`, `ArithmeticSequenceCommand` and `EuclideanPatternCommand` act on the active steps of the lane (S-SEQ-504) and never change the step count.

- **REQ-SEQ-240009** `FillRandomCommand` MUST set each active step on with a probability of `probability` percent, clamped to 0-100, and leave step values unchanged. The same `seed` and `probability` MUST produce the same pattern on every platform.
- **REQ-SEQ-240010** `ArithmeticSequenceCommand` MUST write the value `start + i * common difference` to step `i` of the active velocity mode and switch that step on, for `i` from 0 to `step count` - 1. The command MUST clamp each value to the value range of the active velocity mode (S-SEQ-701) and `step count` to the active step count of the lane. The command MUST change nothing while the active velocity mode has no step values.
- **REQ-SEQ-240011** `EuclideanPatternCommand` MUST distribute `hits` on-steps over `steps` steps with the Bjorklund algorithm, then rotate the pattern right by `rotation` positions (a negative `rotation` rotates left). The command MUST clamp `steps` to 1 through the active step count and `hits` to 0 through `steps`, and MUST switch off every active step at or beyond `steps`. Step values stay unchanged.
- **REQ-SEQ-240018** `RotateStepsCommand` MUST rotate the step values of the active steps right by `rotation` positions (a negative `rotation` rotates left).
- **REQ-SEQ-240019** When the lane timing source is the text grid (S-SEQ-502), `RotateStepsCommand` MUST additionally rotate the entries of the text grid by the same amount and direction, MUST write the rotated grid to the text grid text in canonical form (S-SEQ-502), and MUST keep each step value with its entry.
- **REQ-SEQ-240020** When the lane timing source is the text grid and the text grid text is invalid or has fewer than two entries, `RotateStepsCommand` MUST change nothing.

The editor offers these commands in the lane command menu with a parameter input, see S-SEQ-14.

`RandomGridCommand` replaces the text grid of the lane (S-SEQ-502) and is therefore not limited to the active steps.

- **REQ-SEQ-240012** `RandomGridCommand` MUST generate a text grid with exactly `entry count` entries whose lengths add up to exactly `target length`. `entry count` MUST be between 1 and 64. The command MUST compute lengths with exact integer arithmetic.
- **REQ-SEQ-240013** `target length` MUST be one of 4/1, 2/1, or a note value of S-SEQ-502 (denominator 1, 2, 4, 8, 16, 32 or 64, with an optional suffix t or .). The default is 1/1.
- **REQ-SEQ-240014** `allowed note values` MUST be a selection per denominator (1, 2, 4, 8, 16, 32, 64) of any combination of the plain, dotted (suffix .) and triplet (suffix t) value. Every generated entry MUST be an allowed note value. Entries MAY repeat.
- **REQ-SEQ-240015** The command MUST choose each generated grid with equal probability from all grids that satisfy REQ-SEQ-240012 and REQ-SEQ-240014, where two grids are equal when they have the same entries in the same order. The same parameters and `seed` MUST produce the same grid on every platform.
- **REQ-SEQ-240016** The command MUST apply the generated grid like a text grid entered by the user (S-SEQ-502): the step data is transferred position by position, surplus data is discarded and missing steps receive defaults. The command MUST set the Timing Source of the lane to Text Grid. The command and the Timing Source change are one undo step.
- **REQ-SEQ-240017** When no grid satisfies REQ-SEQ-240012 and REQ-SEQ-240014, the command MUST change nothing and MUST NOT be recorded in the undo history.

#### S-SEQ-240203: Step Editing Commands

| Command | Description | Parameters |
|---------|-------------|------------|
| SetStepOnCommand | Sets a specific step to on/off | step index, on/off state |
| SetStepVelocityCommand | Sets velocity for a specific step (active velocity mode) | step index, velocity value |
| ClearLaneCommand | Turns all steps off | None |
| FillLaneCommand | Turns all steps on | None |

#### S-SEQ-240204: Configuration Commands

| Command | Description | Parameters |
|---------|-------------|------------|
| SetInputModeCommand | Sets lane input mode | input mode (chord-follow/channel) |
| SetFollowIndexCommand | Sets follow index | index (0-15) |
| SetFollowChannelCommand | Sets follow channel | channel (1-16) |
| SetOutputChannelCommand | Sets output channel | channel (1-16) |
| SetTransposeCommand | Sets transpose value | semitones (-24 to +24) |
| SetGateCommand | Sets gate percentage | gate (1-200%) |
| SetVelocityModeCommand | Sets velocity mode | velocity mode |
| SetStepCountCommand | Sets step count | count (1-64) |
| SetTimingSourceCommand | Sets timing source | timing source |
| SetBaseTimingCommand | Sets base timing | base timing, subdivision, swing (0-100%) |
| SetMuteCommand / SetLatchCommand | Sets mute / latch | on/off |
| SetLaneColorCommand | Sets lane color | RGB |
| SetTextGridCommand | Sets text grid content | grid string |
| SetLaneNameCommand | Sets the lane name (truncated to 24 characters) | name |

#### S-SEQ-240205: Lane Clipboard Commands

| Command | Description | Parameters |
|---------|-------------|------------|
| PasteLaneCommand | Replaces the target lane with a copy of a previously copied `LaneState` | clipboard `LaneState` |

Copy is a read-only action (a deep copy of the lane's `LaneState`, S-SEQ-2203) and is not a command; it is not recorded in the undo history. `PasteLaneCommand` pastes every field of `LaneState` (S-SEQ-2201: step data, lane configuration, mute, latch, text grid, lane name), except the lane color, which keeps the target lane's value (colors identify lane position, S-SEQ-20). Solo is not part of `LaneState` (S-SEQ-407) and is never pasted. Pasted values are validated and clamped as in S-SEQ-2403; step count and text grid are applied together so the invariants of S-SEQ-502 and 5.4 hold. Pasting onto the lane that was copied changes nothing. The paste is one undo step and is applied glitch-free (S-SEQ-11).

The clipboard holds at most one `LaneState`, lives in the plugin instance, is session-local, and is not part of the plugin state or presets (S-SEQ-13). Paste does nothing while the clipboard is empty.

#### S-SEQ-240206: Lane Order Commands

| Command | Description | Parameters |
|---------|-------------|------------|
| MoveLaneCommand | Moves a lane from one display position to another; the lanes in between shift by one | from position (0-7), to position (0-7) |

`MoveLaneCommand` changes only the lane display order (S-SEQ-408), not any `LaneState`; it is therefore not a `LaneCommand` (S-SEQ-2403) but a generic undoable command (S-SEQ-23) on the display order. Moving up or down by one is a move to the adjacent position. A move to the same position, or with an out-of-range position, changes nothing and is not recorded. It writes no host parameter and is applied without audio-thread interaction.

### S-SEQ-2403: Command Implementation Pattern

Each lane command derives from `LaneCommand` (S-SEQ-2303), takes `(laneIndex, currentState, params...)`, and implements `doExecute(LaneState&)` and `getName()`. Parameters are validated and clamped to the ranges of S-SEQ-4-8 and 12.

### S-SEQ-2404: Command Execution

When a lane command is executed:

1. `LaneCommand::execute()` captures the lane into `savedState` and calls `doExecute()`
2. The command is pushed onto the undo stack and the redo stack is cleared

When undoing, `savedState` is restored and the command moves to the redo stack.

When redoing, `execute()` is called again and the command moves back to the undo stack.

### S-SEQ-2405: State Capture

All commands store the complete previous state (`savedState`). Commands with random elements (e.g., `FillRandomCommand`) must be deterministic given their parameters: the seed is a command parameter, so redo reproduces the same result.

### S-SEQ-2406: Command Chaining

Multiple commands can be chained together to form complex operations:

```cpp
std::vector<std::unique_ptr<Command>> commands;
commands.push_back(std::make_unique<FillRandomCommand>(laneIndex, currentState, 50, seed));
commands.push_back(std::make_unique<RotateStepsCommand>(laneIndex, currentState, 2));
undoManager.executeMacro(std::move(commands)); // single undo step
```

Commands in a macro run in order; undo reverts them in reverse order. Since each command captures its state in `execute()`, no pre-captured state is stale.

### S-SEQ-2407: UI Integration

Lane commands are triggered from the editor (S-SEQ-14) by menus, keyboard shortcuts, toolbars, or direct manipulation (e.g., clicking a step). Every user edit of lane state, including parameter changes made in the editor, goes through a command.

### S-SEQ-2408: Command Discovery

The plugin provides a registry of available lane commands:

```cpp
class LaneCommandRegistry {
public:
    static LaneCommandRegistry& getInstance();
    
    void registerCommand(const std::string& name, 
                        std::function<std::unique_ptr<LaneCommand>(int, const LaneState&)> factory);
    
    std::unique_ptr<LaneCommand> createCommand(const std::string& name, 
                                                 int laneIndex, 
                                                 const LaneState& state) const;
    
    std::vector<std::string> getCommandNames() const;
};
```

This allows dynamic discovery of available commands for UI generation.
