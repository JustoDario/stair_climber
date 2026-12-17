# Lista de componentes (BOM) de Calleja

Lo que lleva el robot montado, sacado sobre todo del esquema de conexiones
([`cableado/esquema_conexiones.pdf`](cableado/esquema_conexiones.pdf) y su guía, [`cableado/README.md`](cableado/README.md))
y del CAD de la cabeza ([`../cad/cabeza/`](../cad/cabeza/README.md)). Recopilada por Andrés (tarea 1).

Todo se compró en **AliExpress**, salvo la Raspberry Pi, el HC-SR04 y los 3 LEDs, que son un **préstamo de la URJC**.
El montaje sigue la [guía de cableado](cableado/README.md) (dato de Justo, 2026-12-17).

> **Pendiente:** los precios. Las celdas _(pendiente)_ son las que faltan.

## Electrónica

| # | Componente | Cant. | Datos | Para qué | Precio ud. | Dónde |
|---|---|---|---|---|---|---|
| 1 | Batería LiPo 2S 7.4 V 2200 mAh, conector XT60 | 1 | 8.4 V cargada | Alimenta todo el robot. Va dentro de la cabeza | _(pendiente)_ | AliExpress |
| 2 | Servo DS3225 (25 kg·cm) | 6 | 4.8-6.8 V; ≈ 2.40 N·m a 5 V; 60 g (datasheet) | 3 por pierna: cadera, fémur y tibia | _(pendiente)_ | AliExpress |
| 3 | Placa controladora de servos PCA9685 (16 canales, I2C) | 1 | Dirección 0x40; bornero V+/GND para la potencia | La Raspberry le manda las posiciones y ella genera los pulsos de los 6 servos | _(pendiente)_ | AliExpress |
| 4 | Raspberry Pi 3B + tarjeta microSD | 1 | Ubuntu 24.04 + ROS 2 Jazzy | Cerebro del robot | — (préstamo) | URJC (préstamo) |
| 5 | UBEC 8 A (máx. 12 A), entrada 7-25.5 V | 1 | Jumper en **5.0 V** | Alimenta los servos (a través de la PCA9685) | _(pendiente)_ | AliExpress |
| 6 | Convertidor 5 V con salida USB-A + cable USB-A a micro-USB | 1 | — | Alimenta la Raspberry, separada de los servos para que no se reinicie | _(pendiente)_ | AliExpress |
| 7 | Sensor de ultrasonidos HC-SR04 | 1 | 2-400 cm, cono de 15° (datasheet) | Distancia a la contrahuella y al obstáculo. Pegado con silicona en la cara frontal | — (préstamo) | URJC (préstamo) |
| 8 | Raspberry Pi Camera v1.3 (OV5647) + cable plano CSI | 1 | Campo de visión horizontal 53.5° | Ver la escalera y el obstáculo | _(pendiente)_ | AliExpress |
| 9 | Interruptor redondo (tipo KCD1) | 1 | En el cable + de la batería | Encender y apagar el robot | _(pendiente)_ | AliExpress |
| 10 | Pulsador | 1 | Entre GPIO17 y GND | Inicio/parada (obligatorio en el enunciado) | _(pendiente)_ | AliExpress |
| 11 | LED de 5 mm (verde, rojo y amarillo) | 3 | GPIO27, GPIO22 y GPIO5 | Indicar el estado del robot | — (préstamo) | URJC (préstamo) |
| 12 | Resistencia 330 Ω | 3 | — | Una por LED | _(pendiente)_ | AliExpress |
| 13 | Resistencia 1 kΩ | 1 | — | Divisor del ECHO del HC-SR04 (5 V → 3.3 V) | _(pendiente)_ | AliExpress |
| 14 | Resistencia 2 kΩ (o 2 de 1 kΩ en serie) | 1 | — | Divisor del ECHO del HC-SR04 | _(pendiente)_ | AliExpress |
| 15 | Conector XT60 hembra con cable | 1 | — | Sacar la potencia de la batería | _(pendiente)_ | AliExpress |
| 16 | Cables (dupont, de silicona) y termorretráctil | — | Empalmes soldados, siempre con termorretráctil | Conexiones | _(pendiente)_ | AliExpress |

## Mecánica

| # | Componente | Cant. | Datos | Para qué | Precio ud. | Dónde |
|---|---|---|---|---|---|---|
| 17 | Ball caster (bola de Ø 20 mm) | 2 | 30 × 30 × 24 mm, 22 g | Ruedan por la contrahuella al subir. Cara frontal de la cabeza | _(pendiente)_ | AliExpress |
| 18 | Rodamiento del eje de la pierna (cabeza) | 2 | Ø 11 mm exterior, Ø 5 mm interior, 5 mm de ancho | Apoyo del eje de cada pierna en la cabeza | _(pendiente)_ | AliExpress |
| 19 | Rodamiento de la tibia | 4 | Ø 10 mm exterior, Ø 3 mm interior, 3 mm de ancho | 2 por pierna, en la articulación de la tibia | _(pendiente)_ | AliExpress |
| 20 | Varilla de fibra de carbono | 2 | ≈ 97 mm de largo | Refuerzo dentro de los bar linkage de la tibia | _(pendiente)_ | AliExpress |
| 21 | Piezas impresas en 3D: cabeza, tapa y cubierta de la cámara ([`cad/cabeza/`](../cad/cabeza/README.md)); fémures, tibias, bar linkage y conexión de los motores ([`cad/piernas/`](../cad/piernas/README.md)) | — | Cabeza: PLA Aero (cabeza + tapa ≈ 190 g). Piernas: PA6-GF (≈ 150 g las dos). Relleno 35 % giroide ([ajustes](../cad/README.md#ajustes-de-impresión)) | Estructura | _(pendiente)_ | Impresas en la H2D de RoboTech |
| 22 | Tornillería | — | Ver [`../cad/cabeza/README.md`](../cad/cabeza/README.md#tornillería) (cabeza) | Montaje | _(pendiente)_ | AliExpress |

## Total

| | |
|---|---|
| Coste total del robot | _(pendiente: falta el precio de cada componente)_ |
| Masa del robot montado | _(pendiente: pesarlo)_. Piezas impresas: cabeza + tapa ≈ 190 g, piernas ≈ 150 g |
