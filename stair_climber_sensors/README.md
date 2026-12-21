# stair_climber_sensors

Calleja sensors that run on the Raspberry Pi 3B. For now, the **HC-SR04** (task 5): it reads the front distance over
GPIO with `libgpiod` and publishes it as `sensor_msgs/msg/Range` on `/front_distance`, for the orchestrator (task 8).
The simulation (task 7) must publish the same topic, type and frame (rule 4.3).

Quick guide in PDF (usage, published message, node and driver): [`doc/HC-SR04_quick_guide.pdf`](doc/HC-SR04_quick_guide.pdf)
(Spanish version in [`doc/spanish/`](doc/spanish/HC-SR04_guia_rapida.pdf)).

```
HC-SR04 ──GPIO23/24──► hc_sr04_node ──► /front_distance ──► front_distance_monitor (log + LEDs, bench test)
          (GPIO driver:            (sensor_msgs/Range,  └──► orchestrator (task 8)
           src/gpio.cpp)            ~15 Hz)
```

| Executable | What it does |
|---|---|
| `hc_sr04_node` | Measures with the **GPIO driver** (`src/gpio.cpp`, class `HcSr04Gpio`) and publishes `/front_distance` |
| `front_distance_monitor` | **Reads** `/front_distance`: writes the distance to the log, drives the LEDs (optional) and warns if data stops arriving. It is the example of how the orchestrator should read the topic |
| `hc_sr04_probe` | Wiring test **without ROS** (uses the same driver) |
| `range_stats.py` | Mean and standard deviation of N readings, for the trial table |

Why the reader is **outside** the sensor node: the sensor node only measures and publishes, just like the simulated
sensor of task 7. Everything that uses the distance (the monitor, the orchestrator) subscribes to the topic and works
the same in simulation and on the real robot. Besides, the LEDs belong to the start/stop interface: they must not
depend on the sensor node.

## Wiring

Pins from the wiring diagram (`wiring_diagram.pdf`, version of 9 Dec 2026). BCM numbering = line offset in
`gpiochip0`.

| HC-SR04 | Pi (physical pin) | Notes |
|---|---|---|
| VCC | 5V (pin 2) | The sensor needs 5 V [V: datasheet] |
| GND | GND (pin 14) | |
| Trig | GPIO23 (pin 16) | Direct. [H] The HC-SR04 usually accepts 3.3 V as a high level; check it with ours (if the probe says "NO ECHO" with everything wired correctly, this is the first thing to look at) |
| Echo | GPIO24 (pin 18) **through the divider** | **Never direct**: ECHO comes out at 5 V and the Pi GPIO is 3.3 V |

ECHO voltage divider:

```
Echo (5 V) ──[ 1 kΩ ]──┬──► GPIO24 (pin 18)
                       │
                    [ 2 kΩ ]
                       │
                      GND
```

`V_GPIO = 5 V · 2 kΩ / (1 kΩ + 2 kΩ) = 3.33 V`. Without a 2 kΩ, **two 1 kΩ in series** work. Do not use a ratio that
gives more than 3.3 V (e.g. 1 kΩ + 2.2 kΩ gives 3.44 V).

Bench-test LEDs (optional, `leds:=true`, driven by `front_distance_monitor`), with the diagram pins: GPIO22 (pin 15)
→ 330 Ω → red LED, GPIO27 (pin 13) → 330 Ω → green LED, short legs (−) to GND (pin 39). Those pins belong to the
start/stop interface: on the robot it is not launched with `leds:=true`.

## Installation (on the Raspberry Pi, Ubuntu 24.04 + ROS 2 Jazzy)

```bash
cd ~/calleja_ws
rosdep install --from-paths src/stair_climber/stair_climber_sensors --ignore-src -y   # installs libgpiod-dev
colcon build --packages-select stair_climber_sensors
source install/setup.bash
```

If your `colcon` has no `--packages-select`, use plain `MAKEFLAGS=-j1 colcon build`.

**Without network on the Pi:** the `libgpiod` `.deb` files (Ubuntu 24.04, arm64) can be copied to the SD card's
`system-boot` partition from another PC (on the Pi it is `/boot/firmware`) and installed with
`sudo dpkg -i /boot/firmware/arm64/*.deb`. To keep ROS 2 talking only inside the Pi:
`export ROS_AUTOMATIC_DISCOVERY_RANGE=LOCALHOST` (in `~/.bashrc`).

It uses the libgpiod **v1** API (1.6.3 on Ubuntu 24.04 and on Raspberry Pi OS Bookworm). With libgpiod 2.x (newer
distributions) CMake gives a clear error: the v2 API is different.

### Permissions

Without root, the user needs access to `/dev/gpiochip0`:

```bash
ls -l /dev/gpiochip0                 # look at the group (on Ubuntu for Raspberry Pi it is usually dialout)
sudo usermod -aG <group> $USER       # and log out / back in
```

## Usage

**The HC-SR04 needs 5 V on VCC** (at 3.3 V it does not answer: the probe says `NO ECHO`, checked on 2026-12-12). That
is why the ECHO divider is mandatory before connecting it to pin 18.

```bash
# 1) Check the wiring without ROS: one reading every 100 ms (Ctrl+C to quit)
ros2 run stair_climber_sensors hc_sr04_probe            # TRIG 23, ECHO 24, gpiochip0
ros2 run stair_climber_sensors hc_sr04_probe 23 24 gpiochip0

# 2) Sensor node (on the robot, only this)
ros2 launch stair_climber_sensors hc_sr04.launch.py
# Sensor + reader that writes the distance
ros2 launch stair_climber_sensors hc_sr04.launch.py monitor:=true
# Sensor + reader with LEDs (bench test): red < 20 cm, green otherwise, red blinking if no data arrives
ros2 launch stair_climber_sensors hc_sr04.launch.py leds:=true
# Only the reader (e.g. with the simulation)
ros2 run stair_climber_sensors front_distance_monitor

# 3) Watch the distance
ros2 topic echo /front_distance --field range
ros2 topic hz /front_distance

# 4) Statistics of N readings (for the trial table)
ros2 run stair_climber_sensors range_stats.py 50
```

## Topic

| Topic | Type | QoS | Content |
|---|---|---|---|
| `/front_distance` | `sensor_msgs/msg/Range` | reliable, depth 10 | `range` in m (median of the last readings), `radiation_type = ULTRASOUND`, `header.frame_id = ultrasonic_link` |

- Closer than `min_range`: `range = -inf`. Nothing within `max_range`: `range = +inf` (message definition).
- If the sensor does not answer (no power, loose wire) **nothing is published** and a warning shows every 2 s.
  Whoever uses the topic must treat missing messages (timeout) as a sensor failure.

The `sensor_msgs/msg/Range` message has these fields (`ros2 interface show sensor_msgs/msg/Range`):

| Field | Type | Value |
|---|---|---|
| `header.stamp` / `header.frame_id` | time / text | time of the measurement / `ultrasonic_link` |
| `radiation_type` | uint8 | 0 = `ULTRASOUND` |
| `field_of_view` | float32 (rad) | 0.2618 |
| `min_range` / `max_range` | float32 (m) | 0.02 / 4.0 |
| `range` | float32 (m) | the distance; `-inf` / `+inf` out of range |

## `hc_sr04` parameters (`config/hc_sr04.yaml`)

| Parameter | Default | Origin / notes |
|---|---|---|
| `gpio_chip` | `gpiochip0` | GPIO chip of the header on the Pi 3B |
| `trig_gpio` / `echo_gpio` | 23 / 24 | Wiring diagram |
| `rate_hz` | 15.0 | Max 16.7: ≥ 60 ms between triggers [V: datasheet] |
| `median_window` | 5 | Median filter [R: tasks.pdf, 3-5 samples] |
| `speed_of_sound` | 343.0 m/s | Air at ≈ 20 °C |
| `min_range` / `max_range` | 0.02 / 4.0 m | [V: datasheet]; the real useful range comes from the test |
| `field_of_view` | 0.2618 rad | 15° [V: datasheet] |
| `frame_id` | `ultrasonic_link` | To agree with task 7 (sensor link in the URDF) |

## `front_distance_monitor` parameters

| Parameter | Default | Notes |
|---|---|---|
| `near_distance` | 0.20 m | Below it: `[NEAR]` and red LED |
| `timeout` | 0.5 s | No messages for this long = sensor failure (red LED blinks) |
| `print_period` | 0.5 s | How often it writes the distance |
| `gpio_chip` | `gpiochip0` | |
| `led_near_gpio` / `led_far_gpio` | -1 / -1 | -1 = no LEDs. `leds:=true` in the launch sets them to 22 / 27 |

## How it measures

10 µs pulse on TRIG; ECHO goes high for as long as the sound takes to go and come back:
`distance = t · 343 m/s / 2`. The pulse width is measured with the **kernel timestamps** of `libgpiod`'s edge events
(rising and falling), not with a loop in the program, so it does not depend on the Pi load. If ECHO is still high after
the `max_range` time (+2 ms), the reading is `+inf`.

## Tests

```bash
colcon test --packages-select stair_climber_sensors && colcon test-result --verbose
```

`test/test_hc_sr04_math.cpp` (gtest) checks the time → distance conversion, the `±inf` values and the median filter.
It runs in CI (it does not need the Pi).

## Test with known distances (real robot)

Sensor fixed and perpendicular to a smooth wall; distance measured with a tape or calliper from the face of the
transducers. For each distance: `ros2 run stair_climber_sensors range_stats.py 50`.

| Real (cm) | Mean (cm) | Error (cm) | Std. dev. (cm) | Out of range | Notes |
|---|---|---|---|---|---|
| 5 | | | | | |
| 10 | | | | | |
| 20 | | | | | |
| 50 | | | | | |
| 100 | | | | | |

Date, temperature and mounting: _to fill in_. Also log the summary in `docs/ensayos.md`.

## Dependencies

`rclcpp`, `sensor_msgs`, `libgpiod-dev` (v1), `pkg-config`; `rclpy` for `range_stats.py`.
