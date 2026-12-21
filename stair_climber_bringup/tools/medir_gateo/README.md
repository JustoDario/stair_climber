# medir_gateo: real-robot speeds for the autonomy

`stairclimber_vision` has no odometry: it integrates forward motion and turning with `forward_speed`,
`backward_speed` and `spin_rate_dps` (`stair_climber_manager/config/stairclimber_vision.yaml`). Those values come from
Gazebo; on the real robot, with the gait tuned with the weights on, they will differ, and with them the way around
the pipe (distances and 90° turns) goes wrong.

On the Pi, with the robot running normally (`calleja start`, with sensors) and nothing else sending `/cmd_vel`:

```bash
cd /root/calleja_ws/src/stair_climber/stair_climber_bringup/tools/medir_gateo
python3 medir_gateo.py avance 10     # facing a wall 40-80 cm away (the HC-SR04 measures the forward motion)
python3 medir_gateo.py atras 10      # starting ≈ 20 cm from the wall
python3 medir_gateo.py giro 10       # mark the heading with tape, measure the angle and:
python3 medir_gateo.py giro 10 47    # ...e.g. 47°: prints spin_rate_dps
```

Each command prints the line for the YAML (`forward_speed: 0.0123   # m/s, medido en el robot real`). Repeat 2-3
times and use the mean. It sends the same commands as the node (0.05 m/s, 0.5 rad/s) and measures 2.5 s after
stopping, as it was calibrated in Gazebo (the gait keeps moving a little after the stop).
