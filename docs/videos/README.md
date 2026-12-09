# Vídeos de la simulación

Grabados en Gazebo Harmonic el 2026-12-09, con la cámara de un mundo de grabación (copia de `stairs.sdf` con una cámara
fija) y la locomoción del repo: parámetros de `stair_climber_locomotion.yaml` y emotes de
`stair_climber_emotes.yaml`. El vídeo va a x4; el contador de abajo es el tiempo de simulación.

Modelo: tibia larga con el calcetín de TPU normal (`foot:=normal`), cabeza con tapa inferior, lastre frontal de 100 g
(`front_ballast_kg:=0.1`), servos de 5 N·m (`servo_effort:=5.0`, sin saturación de par) y fricción μ = 1. Robot en
y = −0.7 m de la escalera del Lab III (contrahuellas de 179/178/178 mm).

| Vídeo | Qué muestra | Resultado |
|---|---|---|
| [`calleja_escalera_lab3_178mm_x4.mp4`](calleja_escalera_lab3_178mm_x4.mp4) | Robot a ≈ 16 cm de la contrahuella, `climb_178` enviado 3 veces | Sube los 3 peldaños; ≈ 124 s por peldaño; acaba con ≈ 17° de giro |
| [`calleja_showcase_movimientos_x4.mp4`](calleja_showcase_movimientos_x4.mp4) | Con `/cmd_vel` como el teleop: avanzar 16 s, retroceder 16 s, girar a la izquierda y a la derecha hasta ≈ 90°; emote `lift_feet`; avanzar hasta la escalera y `climb_178` × 3 | Avanzar +153 mm (1.6°), retroceder −248 mm; sube los 3 peldaños |

Para verlo en vivo, ver "Uso" en el [README raíz](../../README.md). Los vídeos del cubo de 25 cm están en
[`docs/envolvente/`](../envolvente/README.md).
