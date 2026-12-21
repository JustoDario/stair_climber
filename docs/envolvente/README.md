# 25 × 25 × 25 cm cube check

Videos generated with
[`stair_climber_description/tools/envelope/envelope_video.py`](../../stair_climber_description/tools/envelope/envelope_video.py)
on 2026-12-13, with that day's model: new head (with front casters, camera and HC-SR04), long tibia with the normal
TPU sock (`foot:=normal`) and convention A joint limits.

The robot is drawn with the URDF visual meshes and the FK, inside a 250 mm cube fixed to `base_link`.
- **Red:** triangles outside the cube.
- **Panel:** joint angles, bounding box, how much sticks out of each face and the % of frames with the whole robot
  inside.
- **Computation:** the protrusion is measured on the full mesh (a simplified version is used for drawing).
- **Not checked:** collisions between parts or with the floor. The new folded pose was checked separately: no leg
  point inside the convex hull of the head and no point of one leg closer than 3 mm to the other.

| Video | Reference pose and cube | Frames with the whole robot inside |
|---|---|---|
| [`calleja_envolvente_plegado.mp4`](calleja_envolvente_plegado.mp4) | New folded pose (coxa 0.20, femur 2.00, tibia 2.30472 rad on the left, the right one mirrored). The cube rests on the bottom plane of the head | 11.6 % (folded 100 %; rest/gait and climb 0 %) |
| [`calleja_envolvente_erguido.mp4`](calleja_envolvente_erguido.mp4) | Standing at its maximum height (the deepest reachable foot with the coxa closed). Straight cube resting on the floor | 0 % |
| [`calleja_envolvente_diagonal.mp4`](calleja_envolvente_diagonal.mp4) | The same standing pose, with the cube turned 45° about the vertical | 0 % |

Conclusions (2026-12-13 model, new head):

- **New head:** the casters stick out 24 mm at the front. Folded it measures **242 × 214 × 125 mm** (before,
  222 × 214 × 122) and still fits, with 8 mm to spare in length. Standing it measures 168 × 280 × 277 mm.

Conclusions of 2026-12-09 (long tibia, previous head):

- **Folded:** the previous folded pose (coxa 0.489, femur 2.097, tibia 2.172) **no longer fits** with the long tibia:
  it measures 213 × 256 × 122 mm and sticks out 5.8 mm in width. The new folded pose, with the tibia at its folding
  end stop, measures **222 × 214 × 122 mm** and fits with 28 mm to spare. It is the most compact one of a grid search
  around the previous one (coxa 0.2-0.8, femur 1.8-2.6, tibia 1.6-2.305 rad) without collisions between parts.
- **Standing:** at its maximum height it measures 149 × 280 × 277 mm. It is taller than the cube, so it fits neither
  straight nor on the diagonal. (With the old tibia it measured 141 × 280 × 240 mm and fitted on the diagonal.)
- **Rest / gait:** the rest pose of the locomotion YAML (coxa open 80 mm) does not fit, as before.
- **Sweeps and random configurations:** they cover the whole joint range, so many poses stick out. These are not
  poses the robot will use.
- Justo (2026-12-08): the 25 cm limit only applies at rest, not while moving. The start pose for the demo would have
  to be the folded one; an emote to fold and unfold is missing.

To regenerate them (workspace sourced, ≈ 2-3 min per video):

```bash
cd ~/calleja_ws && source install/setup.bash
T=src/stair_climber/stair_climber_description/tools/envelope/envelope_video.py
D=src/stair_climber/docs/envolvente
for m in plegado erguido diagonal; do python3 $T $m $D/calleja_envolvente_$m.mp4; done
```

When it finishes, the script prints the % of frames inside for each phase. If the meshes change, update this table.
