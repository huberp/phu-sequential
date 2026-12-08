# ARP Plugin Specification v2 - Parameters and Automation

## 12. Parameters and Automation

Only finite, named parameters are automatable.

Global parameters: Thru, Consume, Chord Input Channel.

Lane parameters (per lane): Mute, Latch, Restart Mode, Restart Quantize (Section 4.9), Input Mode, Follow Index (0 to 15), Follow Channel, Output Channel, Transpose, Gate, Timing Source, Base Timing, Subdivision, Swing Amount, Step Count, Velocity Mode.

Step data (on/off, velocity values per step and mode), the text grid, and the lane color (an opaque RGB value per lane) are non-automatable plugin state (Section 13). The text grid and the lane color are not host parameters. The same holds for the lane name and the lane display order (Section 4.8): they are non-automatable plugin state, and parameter IDs are tied to the lane number, never to the display position.

Solo is a temporary processor-local UI state, not a parameter: it is neither host-automatable nor saved in plugin or preset state (Section 4.7).
