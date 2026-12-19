# CAD de la cabeza de Calleja

Cabeza, tapa y cubierta de la cámara del robot, diseñadas por Andrés (Rosi) en FreeCAD 1.1 (tarea 2 del reparto).
Es la **última versión, la que se imprimió** (15-dic-2026): cabeza alargada 5.09 mm para el DS3225, huecos de la
cámara, del HC-SR04, de los LEDs, del interruptor y de la batería.

Las piernas y la conexión de los motores están en [`../piernas/`](../piernas/README.md).

| Carpeta / fichero | Qué es |
|---|---|
| [`planos/planos_cabeza.pdf`](planos/planos_cabeza.pdf) | Hoja técnica de cada pieza: planta, alzado, perfil e isométrica con las cotas generales, y tabla de agujeros (diámetro, posición y profundidad) |
| `stl/` | **Para imprimir.** En mm, ya colocados con la cara de impresión abajo (Z hacia arriba) |
| `step/` | Las piezas en STEP (para abrirlas en cualquier CAD) |
| `fuente/calleja_cabeza_tapa.FCStd` | Fichero de FreeCAD original (cabeza + tapa) |
| `generar_planos.py` | Regenera `stl/` y `planos/` a partir de `step/` (ver abajo) |

## Piezas

| Pieza | Caja (mm, como se imprime) | Volumen | Para qué |
|---|---|---|---|
| `Cabeza` | 139.1 × 139.0 × 54.0 | 111.9 cm³ | Caja de la electrónica (batería, Raspberry, PCA9685, UBEC, convertidor). Cara frontal con los 2 ball casters, la cámara y el HC-SR04; oreja con el rodamiento del eje de la pierna; carcasa del interruptor |
| `Tapa` | 115.1 × 139.0 × 9.0 | 34.6 cm³ | Cierra la cabeza por arriba y sujeta la otra cara de los servos de cadera |
| `CubiertaCamara` | 7.3 × 24.3 × 29.3 (aprox.) | 1.3 cm³ | Tapa delante la placa de la cámara v1.3 |

## Imprimir

Ajustes con los que se imprimió la cabeza real (los de todas las piezas: [`../README.md`](../README.md#ajustes-de-impresión)):

| Ajuste | Valor |
|---|---|
| Impresora | Bambu Lab H2D (de la asociación RoboTech) |
| Material | PLA Aero |
| Boquilla / altura de capa | 0.4 mm / la de por defecto de Bambu Studio |
| Paredes / relleno | Paredes por defecto; relleno 35 %, patrón giroide |
| Soportes | De árbol |
| Gramos | Cabeza + tapa ≈ 190 g (dato de Justo). Tiempo de impresión: no anotado |

Orientación: tal como vienen los STL. La cabeza se imprime con el suelo sobre la cama (sus aristas de abajo no
llevan redondeo para no hacer voladizos) y la tapa plana, con la cara de los bloques del servo hacia arriba.

Antes de montar: los **2 rodamientos** del eje de las piernas (Ø 11 mm exterior, Ø 5 mm interior, 5 mm de ancho;
dato de Justo) entran a presión en su alojamiento (Ø 12 × 5 mm en el CAD; con Ø 11 la pieza se agrietó al meterlo).

## Tornillería

Elegida por el tamaño de cada agujero (tabla de `planos_cabeza.pdf`). Todos los tornillos son M3, salvo los de la cámara:
en los agujeros ciegos de ≈ 4 mm va un **inserto térmico M3** (se mete con el soldador antes de montar). Largo: el mayor
estándar que no pasa de grosor de la pieza que sujeta + profundidad del agujero − 0.5 mm (Justo, 2026-12-19; sustituye a
la lista anterior con rosca chapa ST4.2).

| Dónde | Agujeros | Tornillo | Cant. |
|---|---|---|---|
| Servos de cadera (DS3225) a la cabeza y a la tapa | Ø 3.9 ciego, 6 mm: 4 en la cabeza y 4 en la tapa | Inserto M3 + M3 × 6 (oreja del servo 2 mm + agujero 6 mm) | 8 |
| Tapa a la cabeza (columnas de las esquinas) | Ø 4 pasante en la tapa (3 mm) + Ø 4 ciego de 7 mm en la columna | Inserto M3 + M3 × 8 (tapa 3 mm + agujero 7 mm) | 4 |
| Ball casters, en los extremos de la cara frontal | Ø 3 pasante con avellanado Ø 6.5 por dentro: 2 por bola | M3 × 8 cabeza cilíndrica (DIN 912) + tuerca M3 | 4 |
| Cámara v1.3, en el centro de arriba de la cara frontal: cubierta + placa a la cabeza | Ø 2.2 pasante en la cubierta (7.3 mm) + Ø 1.8 ciego de 6.5 mm en la cabeza | Rosca chapa M2 × 12 | 4 |
| HC-SR04, en el centro de abajo de la cara frontal | 4 colisos de 2.2 mm para M2 con tuerca | **No se usan:** el sensor va pegado con silicona (si no: M2 × 8 + tuerca M2) | 0 |

Total: 12 insertos M3, 8 M3 × 6, 4 M3 × 8 con inserto, 4 M3 × 8 con tuerca y 4 M2 × 12.

Otros huecos: 3 × Ø 5.1 para los **LEDs** de 5 mm, el del **interruptor** (KCD1 redondo), el de los pines del
HC-SR04 y el del cable de la batería. Hay además 4 agujeros Ø 3 de 3 mm de profundidad en la cara frontal, entre las
bolas y el centro (ver la tabla del PDF), sin tornillo asignado.

## Regenerar los STL y los planos

Si cambia un STEP, desde la raíz del repo y con FreeCAD 1.1 (AppImage):

```bash
./FreeCAD_1.1.4-Linux-x86_64-py311.AppImage freecadcmd cad/cabeza/generar_planos.py
```

Los planos llevan las cotas generales y la tabla de agujeros, calculadas del STEP. No son planos de fabricación
completos: para cualquier otra cota, abrir el STEP o el FCStd.
