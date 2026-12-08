# ARP Plugin Specification v2 - Initial State

## 20. Initial State

Each lane starts with timing source Base Timing, base timing 1/16, subdivision straight, swing 0, step count 16, and all steps on. The velocity mode is incoming velocity. The input mode is chord-follow with index 0. The chord input channel is 1. The output channel is 1 (Section 8). Transpose is 0. Gate is 100 percent. Latch is off. Restart Mode is `Never`. Restart Quantize is `NextStep` (Section 4.9). Mute is off. The lane colors default to a fixed palette of 8 distinct colors, assigned in lane order (lane 1 to lane 8); the palette is a named constant (Section 16.3). Thru is off. Consume is on. The lane name is empty (the UI shows "Lane N"). The lane display order is ascending (lane 1 to lane 8).
