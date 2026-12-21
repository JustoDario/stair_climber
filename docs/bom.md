# Calleja bill of materials (BOM)

What the assembled robot carries, taken mostly from the wiring diagram
([`cableado/wiring_diagram.pdf`](cableado/wiring_diagram.pdf) and its guide, [`cableado/README.md`](cableado/README.md))
and from the head CAD ([`../cad/cabeza/`](../cad/cabeza/README.md)). Compiled by Andrés (task 1).

Everything was bought on **AliExpress**, except the Raspberry Pi, the HC-SR04 and the 3 LEDs, which are **on loan from
URJC**. The assembly follows the [wiring guide](cableado/README.md) (Justo's information, 2026-12-17).

Prices were not recorded.

## Electronics

| # | Component | Qty. | Data | Purpose | Source |
|---|---|---|---|---|---|
| 1 | 2S LiPo battery 7.4 V 2200 mAh, XT60 connector | 1 | 8.4 V when charged | Powers the whole robot. Sits inside the head | AliExpress |
| 2 | DS3225 servo (25 kg·cm) | 6 | 4.8-6.8 V; ≈ 2.40 N·m at 5 V; 60 g (datasheet) | 3 per leg: hip, femur and tibia | AliExpress |
| 3 | PCA9685 servo driver board (16 channels, I2C) | 1 | Address 0x40; V+/GND terminal block for power | The Raspberry Pi sends it the positions and it generates the pulses for the 6 servos | AliExpress |
| 4 | Raspberry Pi 3B + microSD card | 1 | Ubuntu 24.04 + ROS 2 Jazzy | The robot's brain | URJC (loan) |
| 5 | 8 A UBEC (max 12 A), 7-25.5 V input | 1 | Jumper at **5.0 V** | Powers the servos (through the PCA9685) | AliExpress |
| 6 | 5 V converter with USB-A output + USB-A to micro-USB cable | 1 | — | Powers the Raspberry Pi, separate from the servos so it does not reboot | AliExpress |
| 7 | HC-SR04 ultrasonic sensor | 1 | 2-400 cm, 15° cone (datasheet) | Distance to the riser and to the obstacle. Glued with silicone on the front face | URJC (loan) |
| 8 | Raspberry Pi Camera v1.3 (OV5647) + CSI ribbon cable | 1 | 53.5° horizontal field of view | Seeing the staircase and the obstacle | AliExpress |
| 9 | Round switch (KCD1 type) | 1 | On the battery + wire | Turning the robot on and off | AliExpress |
| 10 | Push button | 1 | Between GPIO17 and GND | Start/stop (required by the assignment) | AliExpress |
| 11 | 5 mm LED (green, red and blue; the wiring diagram says yellow) | 3 | GPIO27, GPIO22 and GPIO5 | Showing the robot state | URJC (loan) |
| 12 | 330 Ω resistor | 3 | — | One per LED | AliExpress |
| 13 | 1 kΩ resistor | 1 | — | HC-SR04 ECHO divider (5 V → 3.3 V) | AliExpress |
| 14 | 2 kΩ resistor (or 2 × 1 kΩ in series) | 1 | — | HC-SR04 ECHO divider | AliExpress |
| 15 | Female XT60 connector with cable | 1 | — | Taking power from the battery | AliExpress |
| 16 | Wires (dupont, silicone) and heat-shrink | — | Soldered joints, always with heat-shrink | Connections | AliExpress |

## Mechanics

| # | Component | Qty. | Data | Purpose | Source |
|---|---|---|---|---|---|
| 17 | Ball caster (Ø 20 mm ball) | 2 | 30 × 30 × 24 mm, 22 g | Roll along the riser while climbing. Front face of the head | AliExpress |
| 18 | Leg shaft bearing (head) | 2 | Ø 11 mm outer, Ø 5 mm inner, 5 mm wide | Support of each leg shaft in the head | AliExpress |
| 19 | Tibia bearing | 4 | Ø 10 mm outer, Ø 3 mm inner, 3 mm wide | 2 per leg, in the tibia joint | AliExpress |
| 20 | Carbon-fibre rod | 2 | ≈ 97 mm long | Reinforcement inside the tibia bar linkages | AliExpress |
| 21 | 3D-printed parts: head, lid and camera cover ([`cad/cabeza/`](../cad/cabeza/README.md)); femurs, tibias, bar linkages and motor couplings ([`cad/piernas/`](../cad/piernas/README.md)) | — | Head: PLA Aero (head + lid ≈ 190 g). Legs: PA6-GF (≈ 150 g both). 35 % gyroid infill ([settings](../cad/README.md#print-settings)) | Structure | Printed on RoboTech's H2D |
| 22 | Screws | — | See [`../cad/cabeza/README.md`](../cad/cabeza/README.md#screws) (head) | Assembly | AliExpress |

## Mass

| | |
|---|---|
| Mass of the printed parts | Head + lid ≈ 190 g, legs ≈ 150 g (the assembled robot was not weighed) |
