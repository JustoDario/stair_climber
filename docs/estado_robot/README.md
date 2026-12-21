# Robot state: what a controller must publish

Contract for **any** Calleja controller (autonomous behaviour: climbing the staircase, avoiding the pipe...) so that its
state shows on the **LEDs**, in the **log** and in `ros2 topic echo`, without touching the LEDs or the supervisor. If a
controller follows this, the LEDs show it on their own.

```
 sensors, servos, network, Pi, ROS ──► robot_supervisor ──► /diagnostics, /robot_status ──┐
                                       (stair_climber_supervisor)                         ├──► status_leds ──► LEDs G/R/Y
 controller (manager) ─────────────────► /calleja/behavior_state ─────────────────────────┘   (stair_climber_leds)
```

- **`robot_supervisor`** watches the general things (are the sensors arriving? are the servos there? is there
  network? has a node died?). The controller does **not** have to publish any of that.
- **The controller** only says **what it is doing** and, if it gives up, **why**.

## 1. The topic

| | |
|---|---|
| Topic | **`/calleja/behavior_state`** (both managers publish `~/state`, remapped here in their launch files) |
| Type | `std_msgs/msg/String` |
| QoS | `rclcpp::QoS(1).reliable().transient_local()` (the last state reaches whoever connects late) |
| When | **on every state change** and **at start-up** (first state). It does not need repeating |
| Format | `"STATE: reason"` or `"STATE(n): reason"` |

```cpp
// In the constructor
state_pub_ = create_publisher<std_msgs::msg::String>("/calleja/behavior_state",
                                                     rclcpp::QoS(1).reliable().transient_local());

void set_state(State s, const std::string & why)
{
  state_ = s;
  std_msgs::msg::String msg;
  msg.data = std::string(name(s)) + ": " + why;          // e.g. "APPROACH: riser at 0.30 m"
  state_pub_->publish(msg);
  if (s == State::FAILED) {RCLCPP_ERROR(get_logger(), "%s", msg.data.c_str());}
  else {RCLCPP_INFO(get_logger(), "%s", msg.data.c_str());}
}
```

If the controller already publishes on `~/state` (like `stairclimber_vision`), remapping it in its launch file is
enough: `remappings=[('~/state', '/calleja/behavior_state')]`, or add its topic to `controller_state_topics` in
`stair_climber_leds/config/status_leds.yaml`.

When the controller node shuts down, the LEDs notice on their own (the topic is left without publishers) and go back to
rest. Nothing needs publishing on exit.

## 2. State names (what the LEDs see)

Use **these names** (or names containing these words) so the LEDs know what to show. The reason (after the `:`) is
free text: it is what you read in the log.

| State | When to use it | LEDs |
|---|---|---|
| `WAIT_START` | Waiting for the sensors / for the start command | green fast |
| `MEASURE` | Stopped, measuring (camera, sonar) | green slow + blue steady |
| With `TURN`, `ALIGN` or `LOOK` in the name, or starting with `FACE`, or `CORRECT` | Turning | green slow + blue alternating |
| Starts with `CLIMB` (`CLIMB`, `CLIMB_WAIT`...) | Climbing a step or getting ready to climb | green fast + blue steady |
| `STOPPED` | Stopped by the user (button, when it exists) | red slow |
| `DONE` / `DONE(n)` | Finished. **n = steps climbed** | green steady + blue n blinks |
| `FAILED` / `FAILED(n)` | Gives up and leaves the robot stopped. **n = reason** (table below) | red steady + blue n blinks |
| Any other (`APPROACH`, `BACKOFF`, `SIDESTEP`...) | Moving | green slow |

`DONE`, `FAILED` and `STOPPED` are **final**: after them, the controller must not move the robot.

## 3. `FAILED(n)` codes

Put the number **explicitly** in new controllers: `FAILED(4): riser not reached after 120 s`. Without a number, the
LEDs guess it from the text (that is how `stairclimber_vision` and `stairclimber_simple` work).

| n | Reason |
|---|---|
| 1 | Obstacle: cannot find it or cannot back away |
| 2 | Side blocked: cannot go around |
| 3 | Cannot get around the pipe after several attempts |
| 4 | Riser: does not reach it or does not see it |
| 5 | Climb: the emote fails, is rejected or ends without climbing |
| 6 | Tread: cannot move forward on the step |
| 7 | Other (no code) |
| 8-9 | Free for new controllers (document them here) |

## 4. What the controller must NOT do

- **Not** touch the LED GPIOs (`status_leds` uses them).
- **Not** check the network, the temperature, etc. (`robot_supervisor` does).
- It **must** stop the robot if its sensors stop arriving (like the managers' `sensor_timeout_s`): the supervisor only
  warns, it stops nothing.

## 5. How to see it

```bash
ros2 topic echo /calleja/behavior_state      # what the controller is doing
ros2 topic echo /robot_status                # supervisor summary: "OK" or "ERROR: ... | AVISO: ..." (warning)
ros2 topic echo /diagnostics                 # details of each check (calleja/sonar, calleja/wifi...)
ros2 run rqt_robot_monitor rqt_robot_monitor # the same in a window (on the laptop, with ROS over the network)
```

On the Pi, the supervisor and the LEDs **always run** from power-on (`calleja-status` service): there is no need to
launch them. They know whether the robot is stopped, running (and in which mode), crashed or building through the
`calleja` launcher ([`robot/README.md`](../../stair_climber_bringup/robot/README.md#supervisor-and-leds-always-on-calleja-status)).
Log: `calleja leds log -f`.

Full LED table: [`stair_climber_leds/README.md`](../../stair_climber_leds/README.md). What the supervisor checks:
[`stair_climber_supervisor/README.md`](../../stair_climber_supervisor/README.md).
