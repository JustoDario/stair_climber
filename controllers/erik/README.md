# Controllers de Erik

Carpeta de Erik en el torneo ([`TORNEO.md`](../TORNEO.md)). Solo Erik (y su agente) toca esta carpeta. Una subcarpeta
por versión: `erik/<controller>/` con `controller.cmake`, `README.md` y `launch/erik_<controller>.launch.py`
(plantilla: [`referencia/climb_178`](../referencia/climb_178/)).

| Controller | Categoría | Candidato | Puntuación oficial (modelo) | Idea |
|---|---|---|---|---|
| [`subida_rapida`](subida_rapida/) | subida | **Candidato: subida** | 100 / 100 (`baf0606`) | Aproximación con el HC-SR04 + `climb_178` re-temporizado (≈ 54 s/peldaño) + giro corrector entre peldaños |
| [`autonomia_lateral`](autonomia_lateral/) | autonomia | **Candidato: autonomia** | 100 / 100 (`baf0606`) | Rodea el tubo de lado (sin girar), contrahuella en 43-51 s, y sube como `subida_rapida` |
