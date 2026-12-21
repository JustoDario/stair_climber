# Erik's controllers

Erik's folder in the tournament ([`TORNEO.md`](../TORNEO.md)). Only Erik (and their agent) touches this folder. One
subfolder per version: `erik/<controller>/` with `controller.cmake`, `README.md` and `launch/erik_<controller>.launch.py`
(template: [`referencia/climb_178`](../referencia/climb_178/)).

| Controller | Category | Candidate | Official score (model) | Idea |
|---|---|---|---|---|
| [`subida_rapida`](subida_rapida/) | climb (`subida`) | **Candidate: climb** | 100 / 100 (`b939848`) | Approach with the HC-SR04 + re-timed `climb_178` (≈ 54 s/step) + corrective turn between steps |
| [`autonomia_lateral`](autonomia_lateral/) | autonomy (`autonomia`) | **Candidate: autonomy** | 100 / 100 (`b939848`) | Goes around the pipe sideways (without turning), reaches the riser in 43-51 s, and climbs like `subida_rapida` |
