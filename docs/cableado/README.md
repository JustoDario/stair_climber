# Calleja electrical assembly

How everything is connected inside the robot's head, step by step. It is taken from the team's wiring diagram
([`wiring_diagram.pdf`](wiring_diagram.pdf), version of 9 Dec 2026, with the DS3225 servos; Spanish original in
[`spanish/`](spanish/esquema_conexiones.pdf)).

**Proposed pins:** if one is changed because something clashes, update the PDF, this page, the code (see "What the
code uses" at the end) and the figures (`python3 docs/cableado/generar_figuras.py`) at the same time.

No Raspberry Pi at hand? The servos can be mounted and calibrated from the laptop with an Arduino Mega 2560:
[`arduino_mega_calibration.pdf`](arduino_mega_calibration.pdf).

## Summary in 30 seconds

- **2S battery (7.4 V)** → switch → two branches:
  - **UBEC at 5 V** → **PCA9685** board → **6 servos**;
  - **5 V USB converter** → **Raspberry Pi 3B**.
- The Raspberry Pi **commands** the PCA9685 over **I2C** (4 wires). The servo power comes from the UBEC, **never from
  the Pi**.
- **HC-SR04**, **button** and **LEDs** go to the Pi's GPIO pins. The **camera** goes to the CSI connector.
- **All grounds joined.**

## Step 1 · Power

![Power diagram](potencia.png)

1. Solder the **switch** into the battery's **+** wire (XT60 connector).
2. After the switch, split the + into two branches with a **soldered joint** (with heat-shrink):
   - one to the **8 A UBEC**, with the **jumper at 5.0 V**;
   - the other to the **5 V converter** (USB-A output), which powers the Raspberry Pi with a USB-A → micro-USB cable.
3. Join **all the negatives** (battery, UBEC and converter) in a single joint.
4. UBEC output → **V+ / GND** screw terminal of the PCA9685 (the blue one).

Why two branches? When the servos pull at the same time, the voltage drops. If the Pi hung off the same output, it
would reboot.

## Step 2 · The Raspberry Pi and its pins

Look at the board from above, with the USB and Ethernet ports facing down: **pin 1** is at the top right (it has the
square pad). Odd pins are in the inner column and even pins on the edge of the board.

![Raspberry Pi 3B GPIO header](gpio_rpi3b.png)

| Pin | Name | Goes to |
|---|---|---|
| 1 | 3.3V | PCA9685 VCC |
| 2 | 5V | HC-SR04 VCC |
| 3 | GPIO2 (SDA) | PCA9685 SDA |
| 5 | GPIO3 (SCL) | PCA9685 SCL |
| 6 | GND | PCA9685 GND |
| 9 | GND | Button (other leg) |
| 11 | GPIO17 | Start/stop button |
| 13 | GPIO27 | 330 Ω → green LED (+) |
| 14 | GND | HC-SR04 GND |
| 15 | GPIO22 | 330 Ω → red LED (+) |
| 16 | GPIO23 | HC-SR04 TRIG |
| 18 | GPIO24 | HC-SR04 ECHO, **through the divider** (see step 4) |
| 29 | GPIO5 | 330 Ω → blue LED (+) (the original diagram calls it yellow) |
| 39 | GND | − legs of the three LEDs |
| CSI | connector | Camera v1.3 (ribbon cable) |

Full signal diagram:

![Signal diagram](senales.png)

## Step 3 · Servos on the PCA9685

![Servos on the PCA9685 board](pca9685_servos.png)

- Each servo plugs into its column: **brown → GND**, **red → V+**, **orange → signal (PWM)**. If a wire does not reach,
  use a servo extension.
- The channels must match [`servos.yaml`](../../stair_climber_description/config/servos.yaml): 0-2 right leg (hip,
  femur, tibia) and 3-5 left leg (team assembly, 2026-12-16). If they are plugged in another order, change `channel`
  in the YAML.
- The PCA9685 takes its logic at **3.3 V** from the Pi (VCC pin) and the servo power through the terminal block (5 V
  from the UBEC). They are two separate supplies: do not join them.
- Once everything is connected, the next step is calibrating the servos with the GUI: guide with screenshots in
  [`docs/robot_real/`](../robot_real/README.md#4-calibrate-the-servos).

## Step 4 · HC-SR04, button and LEDs

- **HC-SR04:** ECHO comes out at 5 V and the Pi GPIO only takes 3.3 V. Always through the divider:
  `ECHO ──[1 kΩ]──┬── GPIO24 (pin 18)`, and from the same point `──[2 kΩ]── GND`. If you have no 2 kΩ, use two 1 kΩ in
  series. Details in [`stair_climber_sensors`](../../stair_climber_sensors/README.md#wiring).
- **Button:** push button between GPIO17 (pin 11) and GND (pin 9), without a resistor (the Pi's internal pull-up is
  used).
- **LEDs:** long leg (+) towards the 330 Ω resistor and the GPIO; short leg (−) to GND (pin 39).

## Before plugging in the battery

1. UBEC jumper at **5.0 V**. **Never at 7.4 V**: it would burn the servos.
2. Check with the multimeter, with nothing connected, that the UBEC gives 5 V and the converter gives 5 V.
3. All **grounds joined**: battery, UBEC, converter, PCA9685 and Raspberry Pi.
4. Soldered joints, always with **heat-shrink**. A bare + and − touching with the LiPo is a short circuit.
5. No 5 V on the GPIOs: the HC-SR04 ECHO always goes through the divider.
6. The battery is charged outside the robot, with its charger and the balance cable. Below about 7 V the UBEC shuts
   down: charge it before every test.

To check that the Pi sees the PCA9685: `i2cdetect -y 1` (package `i2c-tools`) must show `40`.

## What the code uses

| Connection | Where it is in the code | Status |
|---|---|---|
| PCA9685 on `/dev/i2c-1`, address 0x40, channels 0-5 | `stair_climber_description/config/servos.yaml` | Implemented (`robot.launch.py`) |
| HC-SR04 on GPIO23 (TRIG) / GPIO24 (ECHO) | `stair_climber_sensors` (`trig_gpio`, `echo_gpio`) | Implemented |
| Red (GPIO22), green (GPIO27) and blue (GPIO5) LEDs | `stair_climber_leds` (`status_leds`) | Implemented |
| Button (GPIO17) | — | No code yet (start/stop interface) |
| Camera (CSI) | `camera_ros` (`robot_sensors.launch.py`) | Implemented |

## Files

| File | What it is |
|---|---|
| [`wiring_diagram.pdf`](wiring_diagram.pdf) | The team's wiring diagram (4 pages), redrawn in English by `generar_esquema.py`. Spanish original (made by hand, no source) in `spanish/esquema_conexiones.pdf` |
| `potencia.png`, `senales.png` | Crops of pages 1 and 2 of `wiring_diagram.pdf` (power and signals) |
| `gpio_rpi3b.png`, `pca9685_servos.png` | Figures generated with `generar_figuras.py` (matplotlib) |
| [`arduino_mega_calibration.pdf`](arduino_mega_calibration.pdf) | Servo assembly without the Raspberry Pi, with an Arduino Mega 2560: Mega → PCA9685 wiring, which servo goes on each channel, and step by step. Generated by `generar_pdf_arduino.py` (Spanish version in `spanish/`) |
