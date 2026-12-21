# Raspberry Pi 3B resources: does everything fit on test day?

Measurements from the night of 2026-12-18 on the robot's Pi, **without servos** (only the Pi powered, `dry_run:=true`:
no I2C). Each mode was measured for 120 s with [`medir.py`](../../../stair_climber_bringup/tools/recursos_pi/medir.py)
(one sample every 2 s; the CSV files are in this folder). Legend: **[V]** measured, **[H]** hypothesis,
**[R]** recommendation.

**Condition of every measurement [V]:** the Pi was in **continuous under-voltage** (`throttled=0x50005`) and the CPU
capped at **600 MHz** (half of its 1.2 GHz). It is the worst case: with the 5 V supply fixed, the CPU would have twice
the headroom [H].

![CPU per configuration](cpu_por_configuracion.png)

## Results

CPU in % of one core: the Pi has 4, so the maximum is 400 %. RAM: 899 MB in total.

| Measurement (CSV) | What was running | CPU mean / max | 1-min load | RAM used (min. available) | Max temp. | Errors in the robot log |
|---|---|---|---|---|---|---|
| `m0_reposo_antes` | Only the system + `calleja-status` (supervisor and LEDs) | 20 / 44 % | 0.5 | 313 MB (584) | 46 °C | — |
| `m1_robot_parado` | `calleja start dry_run:=true sensors:=false`, standing still | 147 / 183 % | 2.8 | 406 MB (490) | 51 °C | — |
| `m1b_robot_gateando` | Same, crawling (`/cmd_vel` from the laptop) | 153 / 197 % | 2.1 | 404 MB (493) | 52 °C | 0 overruns, 0 timeouts |
| `m2_robot_sensores_gateando` | `calleja start dry_run:=true` (camera + HC-SR04), crawling | 273 / 300 % | 6.4 | 458 MB (440) | 58 °C | 0 |
| `m3_todo_autonomia_vision` | The above + `stairclimber_vision.launch.py` (vision + autonomy) on the Pi | **392 / 395 %** | **12.2** | 535 MB (359) | 61 °C | 2 overruns |

In `m3` the autonomy worked (10 vision measurements in 120 s and it moved on to `[APPROACH]`), but the Pi was
**saturated**: the 4 cores at 98 % and 12 processes waiting for CPU. Who uses it [V]:

| Process | CPU (`m3`) | RSS |
|---|---|---|
| `stair_vision_node` (vision) | 113 % | 92 MB |
| `camera_ros` (camera, 640 × 480) | 93 % | 78 MB |
| `ros2_control_node` | 78 % | 52 MB |
| `robot_supervisor` | 22 % | 31 MB |
| `robot_state_publisher` | 18 % | 34 MB |
| `status_leds` | 10 % | 29 MB |
| `stairclimber_vision` (autonomy) | 7 % | 33 MB |
| `kinematic_translator` + `foot_trajectory_generator` | 9 % | 90 MB |
| `hc_sr04` | 4 % | 30 MB |
| `medir.py` (the measurement itself) | 10-12 % | 11 MB |

**RAM is not the problem [V]:** with everything together ≥ 350 MB remain available and swap does not grow (27 MB,
from before). **The problem is the CPU.**

## What was tried to lower the CPU (temporary changes, undone afterwards)

Same configuration as `m3` (everything together), changing one thing at a time:

| Measurement | Change | Mean CPU | Load | Effect [V] |
|---|---|---|---|---|
| `m4_todo_camara_5fps` | Camera at 5 fps (`FrameDurationLimits: [200000, 200000]` in `camera_ros`) | 266 % (−126) | 5.8 | Camera 93 → 18 %, vision 113 → 67 %. The autonomy made the same 10 measurements |
| `m5_todo_5fps_control50hz` | + `controller_manager.update_rate` 100 → 50 Hz | 244 % (−22) | 4.0 | `ros2_control` 89 → 76 %, `robot_state_publisher` 16 → 9 %, 0 overruns |
| `m6_todo_5fps_50hz_jsb25` | + `joint_state_broadcaster` at 25 Hz | **218 %** (−26) | 4.9 | Supervisor 16 → 11 %, `robot_state_publisher` 9 → 5 %. `/joint_states` measured at 24.7 Hz |
| `m7_todo_supervisor_nuevo` | Like `m3` (without the three optimisations), with the supervisor and LEDs from `ce1372a` (the supervisor no longer deserialises `/joint_states`; LEDs at 50 ms) | 391 % | 11.9 | Supervisor 22 → 21 %, LEDs 10 → 8.5 %: almost the same. The supervisor's cost with the robot running is not deserialising `/joint_states` [H: the ROS graph query or receiving the messages at 100 Hz] |

With the three changes, everything together uses **218 % of 400** (≈ 55 % of the Pi) at 600 MHz: there is headroom.

Why they are safe [H, not tested with servos]:

- **Camera at 5 fps:** the `stair_climber_vision` README already recommends it ("since the angles are only read with
  the robot stopped, 5-10 fps are plenty"). The autonomy measures every ≈ 2.5 s. In `m3` the camera was already
  running at 9.5 fps instead of 30 because of the saturation.
- **Control at 50 Hz:** the PCA9685 generates the pulses at **50 Hz** (`pwm_frequency_hz: 50` in `servos.yaml`): the
  servo only sees a new position every 20 ms, so half of the writes at 100 Hz never reach the servo. Also, on the real
  robot the I2C write takes up to 15 ms (overruns on 2026-12-17): at 100 Hz (10 ms) it does not fit, at 50 Hz (20 ms)
  it does. Steps and emotes are in seconds, so the trajectory does not change.
- **`/joint_states` at 25 Hz:** the servos are open loop (`/joint_states` is only the commanded position) and it is
  used by the RViz twin, the supervisor and TF. Nothing in the control depends on it.

**They were not left applied [R]:** they change the real robot's behaviour and Justo should approve them and test them
with the servos (gait, `climb_178_real`, calibration GUIs). They are three lines:

```yaml
# stair_climber_description/config/stair_climber_controllers_real.yaml
controller_manager:
  ros__parameters:
    update_rate: 50  # Hz: the PCA9685 sends the pulses at 50 Hz
joint_state_broadcaster:
  ros__parameters:
    update_rate: 25  # Hz (it has to divide update_rate)
```

```python
# stair_climber_bringup/launch/robot_sensors.launch.py, camera_node parameters
'FrameDurationLimits': [200000, 200000],  # 5 fps (µs per image)
```

## What has already been applied (harmless) [V]

With [`optimizar_pi.sh`](../../../stair_climber_bringup/tools/recursos_pi/optimizar_pi.sh) (undone with `--revert`;
details in its [README](../../../stair_climber_bringup/tools/recursos_pi/README.md)):

- Disabled services the robot does not use: `snapd` (there was no snap), `ModemManager`, `lttng-sessiond`, `udisks2`,
  `rsyslog` (it duplicated the journal), `fwupd`, `unattended-upgrades` and their timers; `cloud-init` disabled.
- **apt masked:** during measurement `m1b`, `apt-daily` started by itself to download updates and ate a whole core
  (103 %) for minutes. On test day the same would have happened. Update by hand: `apt update && apt upgrade`.
- Journal limited to 200 MB (it took 830 MB).
- Checked with a reboot: boots in 45 s (kernel + userspace), no failed services; network, Tailscale,
  `calleja-netwatch` and `calleja-status` up; 631 MB of RAM available at rest.

At rest almost nothing changes (20 → 21 % CPU): those services were asleep. What is gained is that none of them wakes
up in the middle of the test (like apt), and disk space.

## Can we launch everything at once on test day?

- **[V] As it is today (at 600 MHz): barely, and badly.** It works, but the Pi is saturated (392 % of 400, load 12).
  With the CPU like that, a delay in the control triggers the KT watchdog (the preempt loop of 2026-12-17; already
  fixed in `lsrc_mov_control`, branch `fix/kt-stale-step`, built on the Pi) and vision runs at fewer fps than it asks
  for.
- **[V] With the three optimisations above: yes**, 218 % (≈ 55 %), without overruns or timeouts in 120 s.
- **[H] With the 5 V supply fixed (1.2 GHz): plenty**, even without the optimisations (twice the CPU).

[R] In order of priority:

1. **Fix the Pi's 5 V** (converter of ≥ 2.5-3 A, short thick cable or soldered to the 5V/GND pins). Besides the CPU,
   the under-voltage rebooted the Pi twice on 2026-12-17.
2. ~~Apply the three optimisations~~ **Applied in the repo on 2026-12-18** (camera 5 fps in
   `robot_sensors.launch.py`, control 50 Hz and `/joint_states` 25 Hz in `stair_climber_controllers_real.yaml`). They
   still need testing with the servos (gait, climb and autonomy).
3. Do not open RViz or the GUI with the real robot during the test (on 2026-12-17 RViz over Tailscale loaded the Pi).
4. If CPU is still short: vision's `processing.every_n` (process 1 of every N images) or a single pose.

## Other observations

- **[V]** The control thread of `ros2_control_node` runs with **real-time priority** (SCHED_FIFO, priority 50 in
  `top`), so the saturated CPU should not starve it. This corrects the hypothesis of 2026-12-17: the 2.4 s block of
  `update()` is not explained by that; its cause is still unknown [H: something in the JTC itself, or the
  under-voltage].
- **[V]** With the robot stopped, `ros2_control_node` uses ≈ 90 % of one core, mostly in two executor threads (not the
  real-time one): at the control rate it publishes `/joint_states`, `/dynamic_joint_states` and the
  `controller_manager` introspection and statistics topics. Lowering the rates reduces it (see above).
- **[V]** Standing still, the FTG sends idle steps and the controller logs 3 lines per step ("Received / Accepted new
  action goal", "Goal reached"), ≈ 5 per second to the journal.
- **[V]** The supervisor (`robot_supervisor`) goes from ≈ 1 % to 21-27 % of one core when the robot is running; with
  `/joint_states` at 25 Hz it drops to 11 %. With version `ce1372a` (without deserialising `/joint_states`) it stays at
  21 % (`m7`). The cost is receiving 100 messages/s over DDS (the graph query already runs at 1 Hz). **Decision
  pending from Justo:** stop watching `/joint_states` by its arrival (only "there is a publisher" + `controller_manager`
  alive) or sample it with a temporary subscription. Both change what the supervisor detects (a hung `ros2_control`).
  With `/joint_states` at 25 Hz (applied on 2026-12-18) the problem almost disappears (11 %), so it is left as it is.
- **[V]** On the Pi, the `feat/status-service` branch does not yet have PR #11 (vision `real_robot:=true`, real-robot
  pose): it was measured with the Gazebo pose. It does not change the CPU [H].
