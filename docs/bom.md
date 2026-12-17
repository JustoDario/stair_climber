# Lista de componentes (BOM) de Calleja

Lo que lleva el robot montado, sacado sobre todo del esquema de conexiones
([`cableado/esquema_conexiones.pdf`](cableado/esquema_conexiones.pdf) y su guía, [`cableado/README.md`](cableado/README.md))
y del CAD de la cabeza ([`../cad/cabeza/`](../cad/cabeza/README.md)). Recopilada por Andrés (tarea 1).

> **Pendiente (Justo):** rellenar las columnas de precio y dónde se compró, y corregir lo que no cuadre con el robot
> real. Las celdas _(Justo)_ son las que faltan.

## Electrónica

| # | Componente | Cant. | Datos | Para qué | Precio ud. | Dónde |
|---|---|---|---|---|---|---|
| 1 | Batería LiPo 2S 7.4 V 2200 mAh, conector XT60 | 1 | 8.4 V cargada | Alimenta todo el robot. Va dentro de la cabeza | _(Justo)_ | _(Justo)_ |
| 2 | Servo DS3225 (25 kg·cm) | 6 | 4.8-6.8 V; ≈ 2.40 N·m a 5 V; 60 g (datasheet) | 3 por pierna: cadera, fémur y tibia | _(Justo)_ | _(Justo)_ |
| 3 | Placa controladora de servos PCA9685 (16 canales, I2C) | 1 | Dirección 0x40; bornero V+/GND para la potencia | La Raspberry le manda las posiciones y ella genera los pulsos de los 6 servos | _(Justo)_ | _(Justo)_ |
| 4 | Raspberry Pi 3B + tarjeta microSD | 1 | Ubuntu 24.04 + ROS 2 Jazzy | Cerebro del robot | _(Justo)_ | _(Justo)_ |
| 5 | UBEC 8 A (máx. 12 A), entrada 7-25.5 V | 1 | Jumper en **5.0 V** | Alimenta los servos (a través de la PCA9685) | _(Justo)_ | _(Justo)_ |
| 6 | Convertidor 5 V con salida USB-A + cable USB-A a micro-USB | 1 | — | Alimenta la Raspberry, separada de los servos para que no se reinicie | _(Justo)_ | _(Justo)_ |
| 7 | Sensor de ultrasonidos HC-SR04 | 1 | 2-400 cm, cono de 15° (datasheet) | Distancia a la contrahuella y al obstáculo. Pegado con silicona en la cara frontal | _(Justo)_ | _(Justo)_ |
| 8 | Raspberry Pi Camera v1.3 (OV5647) + cable plano CSI | 1 | Campo de visión horizontal 53.5° | Ver la escalera y el obstáculo | _(Justo)_ | _(Justo)_ |
| 9 | Interruptor redondo (tipo KCD1) | 1 | En el cable + de la batería | Encender y apagar el robot | _(Justo)_ | _(Justo)_ |
| 10 | Pulsador | 1 | Entre GPIO17 y GND | Inicio/parada (obligatorio en el enunciado) | _(Justo)_ | _(Justo)_ |
| 11 | LED de 5 mm (verde, rojo y amarillo) | 3 | GPIO27, GPIO22 y GPIO5 | Indicar el estado del robot | _(Justo)_ | _(Justo)_ |
| 12 | Resistencia 330 Ω | 3 | — | Una por LED | _(Justo)_ | _(Justo)_ |
| 13 | Resistencia 1 kΩ | 1 | — | Divisor del ECHO del HC-SR04 (5 V → 3.3 V) | _(Justo)_ | _(Justo)_ |
| 14 | Resistencia 2 kΩ (o 2 de 1 kΩ en serie) | 1 | — | Divisor del ECHO del HC-SR04 | _(Justo)_ | _(Justo)_ |
| 15 | Conector XT60 hembra con cable | 1 | — | Sacar la potencia de la batería | _(Justo)_ | _(Justo)_ |
| 16 | Cables (dupont, de silicona) y termorretráctil | — | Empalmes soldados, siempre con termorretráctil | Conexiones | _(Justo)_ | _(Justo)_ |

## Mecánica

| # | Componente | Cant. | Datos | Para qué | Precio ud. | Dónde |
|---|---|---|---|---|---|---|
| 17 | Ball caster (bola de Ø 20 mm) | 2 | 30 × 30 × 24 mm, 22 g | Ruedan por la contrahuella al subir. Cara frontal de la cabeza | _(Justo)_ | _(Justo)_ |
| 18 | Rodamiento del eje de la pierna | _(Justo)_ | Alojamiento de Ø 12 × 5 mm en la cabeza | Apoyo del eje de cada pierna | _(Justo)_ | _(Justo)_ |
| 19 | Piezas impresas en 3D (cabeza, tapa, cubierta de la cámara, piernas, soporte del servo) | — | Material: _(Justo)_ | Estructura | _(Justo)_ | Impresión propia |
| 20 | Tornillería | — | Ver [`../cad/cabeza/README.md`](../cad/cabeza/README.md#tornillería) (cabeza) | Montaje | _(Justo)_ | _(Justo)_ |

## Total

| | |
|---|---|
| Coste total del robot | _(Justo)_ |
| Masa del robot montado | _(Justo: pesarlo)_ |
