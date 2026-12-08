# Comprobación del cubo de 25 × 25 × 25 cm

Vídeos generados con
[`stair_climber_description/tools/envelope/envelope_video.py`](../../stair_climber_description/tools/envelope/envelope_video.py)
el 2026-12-08, con el modelo de ese día: cabeza con tapa inferior y límites de joint de la convención A.

El robot se dibuja con las mallas visuales del URDF y la FK, dentro de un cubo de 250 mm fijo a `base_link`.
- **Rojo:** triángulos que quedan fuera del cubo.
- **Panel:** ángulos de los joints, caja envolvente, lo que sobresale por cada cara y el % de fotogramas con todo
  el robot dentro.
- **Cálculo:** la protrusión se mide con la malla completa (para dibujar se usa una versión simplificada).
- **No comprueba:** colisiones entre piezas ni con el suelo.

| Vídeo | Postura de referencia y cubo | Fotogramas con todo el robot dentro |
|---|---|---|
| [`calleja_envolvente_plegado.mp4`](calleja_envolvente_plegado.mp4) | Plegada (coxa 0.489, fémur 2.097, tibia 2.172 rad en la izquierda, la derecha en espejo). El cubo apoya en el plano inferior de la cabeza | 12.6 % (plegado 100 %; reposo/marcha 0 %) |
| [`calleja_envolvente_erguido.mp4`](calleja_envolvente_erguido.mp4) | De pie a su máxima altura (pie en x = −35, z = −216 mm respecto a la cadera, coxa cerrada; cuerpo a 206.6 mm del suelo). Cubo recto apoyado en el suelo | 0 % |
| [`calleja_envolvente_diagonal.mp4`](calleja_envolvente_diagonal.mp4) | La misma postura de pie, con el cubo girado 45° en vertical (robot en diagonal) y apoyado en el suelo | **37.7 %** (postura de pie 100 %, barrido de la tibia 100 %) |

Conclusiones (modelo del 2026-12-08):

- **De pie y recto no cabe:** mide 141 × 280 × 240 mm. El extremo superior de cada fémur, junto a la cadera, llega
  a y = ±139.8 mm y se sale 14.8 mm por cada lado.
- **De pie y en diagonal (45°) sí cabe:** 229 × 230 × 240 mm en los ejes del cubo. Cabe con cualquier giro entre
  34° y 56°.
- **Reposo / marcha:** la postura de reposo del YAML de locomoción, que es la de marcha con la coxa abierta 80 mm,
  mide 187 × 370 × 121 mm y no cabe en ninguna orientación probada.
- **Plegado:** el robot plegado cabe con el cubo recto (213 × 220 × 122 mm).
- **Barridos y configuraciones al azar:** recorren todo el rango de los joints, así que muchas posturas se salen.
  No son posturas que el robot vaya a usar.

Para regenerarlos (workspace sourced, ≈ 2-3 min por vídeo):

```bash
cd ~/calleja_ws && source install/setup.bash
T=src/stair_climber/stair_climber_description/tools/envelope/envelope_video.py
D=src/stair_climber/docs/envolvente
for m in plegado erguido diagonal; do python3 $T $m $D/calleja_envolvente_$m.mp4; done
```

Al terminar, el script imprime el % de fotogramas dentro de cada fase. Si cambian las mallas, actualiza esta tabla.
