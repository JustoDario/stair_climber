# Comprobación del cubo de 25 × 25 × 25 cm

Vídeos generados con
[`stair_climber_description/tools/envelope/envelope_video.py`](../../stair_climber_description/tools/envelope/envelope_video.py)
el 2026-12-13, con el modelo de ese día: cabeza nueva (con casters frontales, cámara y HC-SR04), tibia larga con el
calcetín de TPU normal (`foot:=normal`) y límites de joint de la convención A.

El robot se dibuja con las mallas visuales del URDF y la FK, dentro de un cubo de 250 mm fijo a `base_link`.
- **Rojo:** triángulos que quedan fuera del cubo.
- **Panel:** ángulos de los joints, caja envolvente, lo que sobresale por cada cara y el % de fotogramas con todo
  el robot dentro.
- **Cálculo:** la protrusión se mide con la malla completa (para dibujar se usa una versión simplificada).
- **No comprueba:** colisiones entre piezas ni con el suelo. La postura plegada nueva sí se comprobó aparte: ningún
  punto de las piernas dentro del casco convexo de la cabeza y ninguno de una pierna a menos de 3 mm de la otra.

| Vídeo | Postura de referencia y cubo | Fotogramas con todo el robot dentro |
|---|---|---|
| [`calleja_envolvente_plegado.mp4`](calleja_envolvente_plegado.mp4) | Plegada nueva (coxa 0.20, fémur 2.00, tibia 2.30472 rad en la izquierda, la derecha en espejo). El cubo apoya en el plano inferior de la cabeza | 11.6 % (plegado 100 %; reposo/marcha y subida 0 %) |
| [`calleja_envolvente_erguido.mp4`](calleja_envolvente_erguido.mp4) | De pie a su máxima altura (el pie más hondo alcanzable con la coxa cerrada). Cubo recto apoyado en el suelo | 0 % |
| [`calleja_envolvente_diagonal.mp4`](calleja_envolvente_diagonal.mp4) | La misma postura de pie, con el cubo girado 45° en vertical | 0 % |

Conclusiones (modelo del 2026-12-13, cabeza nueva):

- **Cabeza nueva:** los casters sobresalen 24 mm por delante. Plegado mide **242 × 214 × 125 mm** (antes
  222 × 214 × 122) y sigue cabiendo, con 8 mm de margen en largo. De pie mide 168 × 280 × 277 mm.

Conclusiones del 2026-12-09 (tibia larga, cabeza anterior):

- **Plegado:** la postura plegada anterior (coxa 0.489, fémur 2.097, tibia 2.172) ya **no cabe** con la tibia
  larga: mide 213 × 256 × 122 mm y se sale 5.8 mm de ancho. La nueva postura plegada, con la tibia en su tope de
  plegado, mide **222 × 214 × 122 mm** y cabe con 28 mm de margen. Es la más compacta de una búsqueda en rejilla
  alrededor de la anterior (coxa 0.2-0.8, fémur 1.8-2.6, tibia 1.6-2.305 rad) sin choques entre piezas.
- **De pie:** a la máxima altura mide 149 × 280 × 277 mm. Es más alto que el cubo, así que no cabe ni recto ni en
  diagonal. (Con la tibia antigua medía 141 × 280 × 240 mm y cabía en diagonal.)
- **Reposo / marcha:** la postura de reposo del YAML de locomoción (coxa abierta 80 mm) no cabe, igual que antes.
- **Barridos y configuraciones al azar:** recorren todo el rango de los joints, así que muchas posturas se salen.
  No son posturas que el robot vaya a usar.
- Justo (2026-12-08): el límite de 25 cm solo aplica en reposo, no durante el movimiento. La postura de arranque
  para la demo tendría que ser la plegada; falta un emote para plegar y desplegar.

Para regenerarlos (workspace sourced, ≈ 2-3 min por vídeo):

```bash
cd ~/calleja_ws && source install/setup.bash
T=src/stair_climber/stair_climber_description/tools/envelope/envelope_video.py
D=src/stair_climber/docs/envolvente
for m in plegado erguido diagonal; do python3 $T $m $D/calleja_envolvente_$m.mp4; done
```

Al terminar, el script imprime el % de fotogramas dentro de cada fase. Si cambian las mallas, actualiza esta tabla.
