# Registro de ensayos

Ensayos de simulación y del robot real, incluidos los fallidos (regla 3.5 de `CONTRIBUTING.md`). El detalle de
cada uno (tablas de resultados, parámetros y explicación) está en el README que se enlaza.

## Simulación (Gazebo Harmonic, sin GUI)

Condiciones comunes, salvo que se indique otra cosa:
- `servo_effort:=5.0` (sin saturación de par);
- `front_ballast_kg:=0.1`;
- fricción del suelo y de la escalera μ = 1;
- escalera de prueba `test_stairs_150` (3 × 150 mm, y = 2 m).

| Fecha | Ensayo | Resultado | Detalle |
|---|---|---|---|
| 2026-12-07 | Subida F2 con casters (9 intentos) | Falla: la cabeza pivota morro abajo | `CLAUDE.md` |
| 2026-12-07 | Subida sin casters, con 0 / 50 / 100 g de lastre | Solo sube con 100 g; con 0 y 50 g cae hacia atrás | [locomotion](../stair_climber_locomotion/README.md#subida-emote-climb_150-estimado-calibrado-en-simulación-el-2026-12-08) |
| 2026-12-08 | Gateo con zancada larga y con zancada corta delante del centro de masas | Larga: +50° de giro en 12 s. Corta: +161 mm/16 s con 1.1° | [locomotion](../stair_climber_locomotion/README.md#gait-de-gateo-estimado-ajustado-en-simulación-el-2026-12-08) |
| 2026-12-08 | Alineación contra la contrahuella desde 0°, +10°, −15° y +28° | Yaw final 0.6-0.8° | locomotion |
| 2026-12-08 | `climb_150` × 3 con la cabeza sin tapa (fondo abierto) | Sube los 3 peldaños (2 de 2) | locomotion |
| 2026-12-08 | `climb_150` × 3 con tapa inferior, empuje a z = −190 | Falla en el peldaño 1 (5 de 5; también con 7 y 40 g de tapa, malla fina y `box`) | locomotion |
| 2026-12-08 | `climb_150` × 3 con tapa, empuje a z = −196 / −200 | Sube los 3 peldaños (4 de 4, arrancando a +10° y 0°) | locomotion |
| 2026-12-08 | Retroceder y girar con la nueva postura de reposo | Retroceder: −449 mm/30 s, < 1°. Girar: 4-4.5°/s | [locomotion](../stair_climber_locomotion/README.md#retroceder-y-girar-sobre-sí-mismo-2026-12-08-con-la-tapa-inferior-de-la-cabeza) |
| 2026-12-08 | Avanzar en arco (vx = 0.05, wz = ±0.15) | Gira ≈ 3 veces menos de lo pedido | locomotion |
| 2026-12-08 | Cubo de 25 cm (FK sobre las mallas) | De pie recto no cabe (280 mm de ancho). En diagonal sí. Reposo/marcha: 370 mm | [envolvente](envolvente/README.md) |
| 2026-12-09 | Tibia larga + calcetín normal: `climb_150` antiguo en la escalera de 179 mm | No arranca (puntos fuera del alcance de la IK nueva) | [locomotion](../stair_climber_locomotion/README.md#subida-emotes-climb_178-y-climb_150-estimado-calibrado-en-simulación-el-2026-12-09-tibia-larga) |
| 2026-12-09 | Tibia larga: elevación con los pies en x = −8 / −14 / −18, escalera de 179 mm | −8 vuelca hacia atrás; −14 y −18 suben el peldaño | locomotion |
| 2026-12-09 | Tibia larga: `climb_178` × 3 en la escalera del Lab III (0° y +10°; y la grabación del vídeo) | Sube los 3 peldaños (3 de 3), yaw final ≈ 17° | locomotion |
| 2026-12-09 | Tibia larga: `climb_150` × 1 en la escalera de prueba | Sube | locomotion |
| 2026-12-09 | Showcase (avanzar, retroceder, giros, `lift_feet`, `climb_178` × 3) | Todo correcto; sube los 3 peldaños | [vídeos](videos/README.md) |
| 2026-12-09 | Tibia larga: avanzar, retroceder, girar y arco con el teleop | +138 mm/16 s (1.9°), −416 mm/28 s (0.9°), ≈ 3.8°/s | locomotion |

Sin probar todavía:
- par real de los servos;
- calcetín grande (`foot:=large`);
- subida con tapa a μ = 0.4 o con menos lastre.

## Robot real

Sin ensayos todavía.
