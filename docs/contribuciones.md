# Contribution log

Basis for the self-assessment report (the rubric requires ≥ 250 characters of justification per member; if it is
missing, the whole group gets a 1 in that section). Each member adds their rows in the same PR where they do the work.

| Date | Member | Task | PR / commit |
|-------|------------|-------|-------------|
| — | Justo Valverde | Robot CAD and export to URDF with Phobos (`stair_climber_description`) | d8ba36c |
| — | Juansnm | Early PyBullet simulation with a 6-step staircase (`simulacion/`) | bd74fdb |
| 2026-12-03 | Justo Valverde | Project rules, CI and PR template | — |
| 2026-12-03 | Justo Valverde | Locomotion (crawling) and climbing concept validated; context document (`docs/contexto/`) and `CLAUDE.md` | — |
| 2026-12-04 | Justo Valverde | ROS 2 packages `stair_climber_description` and `stair_climber_bringup` (xacro, ros2_control, Gazebo with a staircase); context PDF v1.1 with the CAD geometry | — |
| 2026-12-06 | Justo Valverde | Joint limits and zero of the tibias and femurs in the model; hip servo fixed to the head; new crawling pose in simulation | — |
| 2026-12-07 | Justo Valverde | Servo angle convention on the 6 joints ([0, π], right = π − left); new femur range (it can point down); crawling pose renumbered | — |
| 2026-12-07 | Justo Valverde | Crawling (F0) in simulation with the `legged_servo_robot_control` framework (`thirdparty.repos`): `stair_climber_locomotion` package with the leg IK, the gait (both legs at once) and a test emote; `simulation.launch.py` launches the gait; CI imports the framework | — |
| 2026-12-07 | Justo Valverde | Gazebo world with the measured Lab III staircase (11 steps, riser 179/178 mm, tread 298.2 mm with chamfer, width 1.95 m); straight crawling in simulation with a per-leg trim and arcs; keyboard teleop; context PDF v1.3 with the measured riser | — |
| 2026-12-15 | Erik Aymat | `stair_climber_vision` package (C++ node with OpenCV): publishes the robot angle to the staircase (`/vision/stairs/angle`) and the pipe bearing (`/vision/obstacle/angle`) from `/camera/image_raw`; measured in Gazebo the two rest poses of the robot (nose down / nose up) and their effect on the angles | #4 |
| 2026-12-16 | Erik Aymat | Vision, fixes from the Gazebo review: a single node measures each image with both poses (`/vision/nose_up/*`), pose switchable at run time, quality topic `/vision/stairs/quality`, the foot of the riser discarded as a false pipe and −32 % CPU compared with two nodes | #5 |
| 2026-12-16 | Erik Aymat | Vision: `vertical_edges` method to detect the pipe by its shape (its sides are vertical edges in 3D) and a background colour range for the `color` method, with the grey Ø 11 cm PVC pipe | #6 |
| 2026-12-16 | Erik Aymat | Simulation and manager with the team's data: grey Ø 11 cm PVC pipe and beige staircase and floor in Gazebo; obstacle radius in `stairclimber_simple` and `stairclimber_vision` | #7 |
| 2026-12-16 | Erik Aymat | Real-robot camera on the Pi: image rotated 180° in the sensor (`camera_orientation`) and libcamera 0.8.0 built on the Pi, because the apt one publishes no images (IPA module with an invalid signature) | #8 |
| 2026-12-16 | Erik Aymat | Calibration of the real camera (45 images, RMS 0.17 px, `plumb_bob` distortion) and real-robot rest pose for vision (`real_robot:=true`), with the process documented step by step | #11 (under review) |
| 2026-12-17 | Erik Aymat | Controller tournament: `controllers/erik/subida_rapida` (climb candidate: approach with the HC-SR04, `climb_178` emote re-timed with a generator, corrective turn between steps and an approach watchdog; **100/100** in the official battery with the frozen model `b939848`, 54.8 s per step, against 39.3 for the reference) and `controllers/erik/autonomia_lateral` (autonomy candidate: goes around the pipe moving sideways with `side_left`/`side_right`, reaches the riser in 43-51 s without touching the pipe and climbs the 3 steps; **100/100**). Trials, failed ones included, in their READMEs | #17 |
| 2026-12-17 | Andrés (Rosi) | CAD of the head, the lid and the camera cover (FreeCAD 1.1): STEP, print-ready STL, dimensioned drawings with a hole table (`cad/cabeza/`, generated with `generar_planos.py`) and screws. Robot bill of materials (`docs/bom.md`), from the wiring diagram and the task 1 electronics study | — |
| 2026-12-17 | Justo Valverde | STL of the printed legs (`cad/piernas/`: femurs, tibia, bar linkage and motor couplings), print settings for every part (`cad/README.md`) and BOM data: where each component was bought, bearings, carbon-fibre rods, materials and printed masses | #18 |
