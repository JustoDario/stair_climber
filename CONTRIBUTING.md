# Project rules (stair_climber / "Calleja")

Mandatory rules for every team member and for any AI agent working in this repository. If a rule gets in the way, it
is changed in this file through a PR, not ignored.

## 1. Git workflow

1. `main` always builds and passes CI. Nobody pushes straight to `main`.
2. Each task goes on its own branch: `feat/<topic>`, `fix/<topic>`, `docs/<topic>`, `sim/<topic>`, `hw/<topic>`.
3. Everything enters `main` through a Pull Request, with CI green and a review from at least **one other** team
   member.
4. Small commits with a descriptive message in the imperative
   (`Add gz_ros2_control config for leg joints`, `Fix missing inertial in left femur`).
5. Each member commits with **their own GitHub account** (real name and email set in `git config`). The git history is
   the evidence for the self-assessment report.

## 2. AI agents (Claude, Copilot, ChatGPT, Cursor, ...)

1. AI agents **are not listed as authors or collaborators**: no `Co-Authored-By: <AI>` lines, no "Generated with ...",
   no commits with AI emails. CI checks it and fails if it finds them.
2. The commit author is the person who reviewed and understands the change. If you do not understand it, do not push
   it.
3. Agents do not commit, push or open PRs unless the member explicitly asks them to.
4. Agents do not invent physical data (masses, torques, dimensions, test results). If a value is not measured or in a
   datasheet, it is marked as estimated (see rule 4.2).

## 3. Documentation (it counts directly in the grading rubric)

1. **Every significant change is explained in the matching README** in the same PR:
   - change inside a package → `<package>/README.md`;
   - change that affects installation, usage or structure → root `README.md`.
   "Significant" = new launch file, node, parameter, topic, controller, sensor, change of the physical model, change of
   hardware or change in how something is run.
2. Every ROS 2 package has a `README.md` with: what it does, how to launch it, main topics/parameters and
   dependencies. CI fails if a package has no README.
3. READMEs are written as the **user and maintenance manual** that is handed in: exact, copyable commands and
   screenshots when they help.
4. Each member logs what they do in [`docs/contribuciones.md`](docs/contribuciones.md) (date, task, PR). Without this
   log we cannot back the self-assessment report (≥ 250 characters per member; if it is missing, **the whole group
   gets a 1** in that section).
5. Trials (simulation and real) are logged in `docs/` with date, conditions and result, failed ones included: the
   technical report requires "tests performed".

## 4. Robot model and simulation

1. **A single source of truth** for the robot: `stair_climber_description`. Copying URDF or meshes into other packages
   is forbidden; they are referenced with `package://stair_climber_description/...`.
2. Every physical parameter of the model (mass, inertia, joint limit, torque, velocity, friction, environment
   dimensions) states its origin in a comment: `<!-- medido -->` (measured), `<!-- datasheet: <servo> -->` or
   `<!-- estimado: <reason> -->` (estimated).
3. Joint, topic and controller names are **the same in simulation and on the real robot**. Only the `ros2_control`
   hardware plugin changes.
4. SI units and REP-103/REP-105 conventions (x forward, z up; `base_link`, `odom`).
5. Any mechanical change checks the maximum envelope of **25 × 25 × 25 cm**. Breaking a constraint of the assignment
   caps the grade at 50 %.

## 5. Code

1. Stack: ROS 2 Jazzy, Gazebo Harmonic, `ros2_control`. MoveIt is not used.
2. ROS 2 nodes in **C++ (rclcpp)**; Python only for launch files and helper scripts.
3. Minimal, direct changes: no abstractions that are not used yet.
4. No absolute paths from your PC in the code or the models.
5. Do not commit `build/`, `install/`, `log/`, temporary files or binaries over 10 MB (heavy CAD sources are linked
   from the README).

## 6. Continuous integration (CI)

CI (`.github/workflows/ci.yml`) runs on every PR and every push to `main`:

- **hygiene**: no AI attribution in commits, no forbidden files or files > 10 MB, every package has a README, a warning
  if a package changes without touching its README.
- **build**: `rosdep install`, `colcon build` and `colcon test` on `ros:jazzy`.
- **urdf**: generates the URDF from the xacro and validates it with `check_urdf`.

If CI fails, the PR is not merged. To reproduce it locally:

```bash
cd ~/calleja_ws
rosdep install --from-paths src --ignore-src -y
colcon build --symlink-install && colcon test && colcon test-result --verbose
```
