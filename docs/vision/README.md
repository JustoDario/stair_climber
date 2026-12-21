# Review of `stair_climber_vision`

[`stair_climber_vision_report.pdf`](stair_climber_vision_report.pdf) (2026-12-16; Spanish version in
[`spanish/`](spanish/informe_stair_climber_vision.pdf)): what was observed in Gazebo when using the vision node from
`stairclimber_vision`, and the proposed improvements, without tuning anything to the simulation:

1. the angles depend on the configured pitch, and the robot rests in two poses;
2. CPU cost on the Pi 3B;
3. false obstacle at the foot of the riser;
4. the shadow shifts the pipe bearing;
5. minimum distance to the riser;
6. validation with the real camera (calibration, focus and rosbag).

The screenshots in `img/` are from Gazebo (`p*_raw.png`: raw camera image; the rest, `/vision/debug_image`).
Regenerate the PDF (it computes figure 2 from the raw images):

```bash
python3 docs/vision/generar_informe_vision.py   # needs matplotlib, numpy and opencv
```
