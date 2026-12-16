# ARP Plugin Specification v2 - Parameters and Automation

## S-SEQ-12: Parameters and Automation

Only finite, named parameters are automatable.

Global parameters: Thru, Consume, Chord Input Channel.

Lane parameters (per lane): Mute, Latch, Restart Mode, Restart Quantize (S-SEQ-409), Input Mode, Follow Index (0 to 15), Follow Channel, Output Channel, Transpose, Gate, Timing Source, Base Timing, Subdivision, Swing Amount, Step Count, Velocity Mode.

Step data (on/off, velocity values per step and mode), the text grid, and the lane color (an opaque RGB value per lane) are non-automatable plugin state (S-SEQ-13). The text grid and the lane color are not host parameters. The same holds for the lane name and the lane display order (S-SEQ-408): they are non-automatable plugin state, and parameter IDs are tied to the lane number, never to the display position.

Solo is a temporary processor-local UI state, not a parameter: it is neither host-automatable nor saved in plugin or preset state (S-SEQ-407).
