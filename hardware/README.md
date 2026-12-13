# Wired optical chat node schematic

Open `optical-chat-node-wired.kicad_pro` or the `.kicad_sch` in KiCad. The PDF
is an exported preview. Keep the `.kicad_sym` files and
`sym-lib-table` alongside the schematic.

This schematic represents one node. Matching labels connect the Nucleo and off-board connectors.
U1 and U2 use the MCP6021 DIP-8 pin assignments, with NC and VREF pins left unconnected. Passive bypass and servo
supply connections are shown separately.

The pins for STM32 are named 1-11, these numbers are just for representation, not actual pin numbers. 
Pins 6 and 7 represent PA12 and PA10: they must be connected with a physical jumper. 

| Named pin | Logical connection |
| --- | --- |
| 1, 2, 3 | 5 V, 3.3 V, GND |
| 4, 5 | PA9 TX, PA7 COMP2 positive input |
| 6, 7 | PA12 COMP2 output, PA10 USART1 RX |
| 8, 9 | PA8 pan PWM, PA11 tilt PWM |
| 10, 11 | PA0 joystick VRx, PA1 joystick VRy |

