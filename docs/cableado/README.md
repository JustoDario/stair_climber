# Montaje eléctrico de Calleja

Cómo se conecta todo dentro de la cabeza del robot, paso a paso. Está sacado del esquema de conexiones del equipo
([`esquema_conexiones.pdf`](esquema_conexiones.pdf), versión del 9-dic-2026, con los servos DS3225).

**Pines propuestos:** si se cambia alguno porque algo choca, hay que actualizar a la vez el PDF, esta página, el código
(ver "Qué usa el código" al final) y las figuras (`python3 docs/cableado/generar_figuras.py`).

¿No tienes la Raspberry a mano? Los servos se pueden montar y calibrar desde el portátil con una Arduino Mega 2560:
[`arduino_mega_calibracion.pdf`](arduino_mega_calibracion.pdf).

## Resumen en 30 segundos

- **Batería 2S (7.4 V)** → interruptor → dos ramas:
  - **UBEC a 5 V** → placa **PCA9685** → **6 servos**;
  - **convertidor 5 V USB** → **Raspberry Pi 3B**.
- La Raspberry **manda** a la PCA9685 por **I2C** (4 cables). La fuerza de los servos sale del UBEC, **nunca de la Pi**.
- **HC-SR04**, **botón** y **LEDs** van a los pines GPIO de la Pi. La **cámara** va al conector CSI.
- **Todos los GND unidos.**

## Paso 1 · Potencia

![Esquema de potencia](potencia.png)

1. Suelda el **interruptor** en el cable **+** de la batería (conector XT60).
2. Después del interruptor, divide el + en dos ramas con un **empalme soldado** (con termorretráctil):
   - una al **UBEC 8 A**, con el **jumper en 5.0 V**;
   - otra al **convertidor 5 V** (salida USB-A), que alimenta la Raspberry con un cable USB-A → micro-USB.
3. Une **todos los negativos** (batería, UBEC y convertidor) en un mismo empalme.
4. Salida del UBEC → bornero de tornillo **V+ / GND** de la PCA9685 (el azul).

¿Por qué dos ramas? Cuando los servos tiran a la vez, la tensión cae. Si la Pi colgara de la misma salida, se
reiniciaría.

## Paso 2 · La Raspberry y sus pines

Mira la placa desde arriba, con los USB y el Ethernet hacia abajo: el **pin 1** queda arriba a la derecha (tiene la
soldadura cuadrada). Los pines impares están en la columna interior y los pares en el borde de la placa.

![Conector GPIO de la Raspberry Pi 3B](gpio_rpi3b.png)

| Pin | Nombre | Va a |
|---|---|---|
| 1 | 3.3V | PCA9685 VCC |
| 2 | 5V | HC-SR04 VCC |
| 3 | GPIO2 (SDA) | PCA9685 SDA |
| 5 | GPIO3 (SCL) | PCA9685 SCL |
| 6 | GND | PCA9685 GND |
| 9 | GND | Botón (otra pata) |
| 11 | GPIO17 | Botón inicio/parada |
| 13 | GPIO27 | 330 Ω → LED verde (+) |
| 14 | GND | HC-SR04 GND |
| 15 | GPIO22 | 330 Ω → LED rojo (+) |
| 16 | GPIO23 | HC-SR04 TRIG |
| 18 | GPIO24 | HC-SR04 ECHO, **por el divisor** (ver paso 4) |
| 29 | GPIO5 | 330 Ω → LED amarillo (+) |
| 39 | GND | Patas − de los tres LEDs |
| CSI | conector | Cámara v1.3 (cable plano) |

Esquema completo de las señales:

![Esquema de señales](senales.png)

## Paso 3 · Servos en la PCA9685

![Servos en la placa PCA9685](pca9685_servos.png)

- Cada servo se enchufa en su columna: **marrón → GND**, **rojo → V+**, **naranja → señal (PWM)**. Si un cable no
  llega, usa un alargador de servo.
- Los canales tienen que coincidir con [`servos.yaml`](../../stair_climber_description/config/servos.yaml): 0-2
  pierna derecha (cadera, fémur, tibia) y 3-5 pierna izquierda (montaje del equipo, 2026-12-16). Si se enchufa otro
  orden, cambia el `channel` del YAML.
- La PCA9685 lleva la lógica a **3.3 V** de la Pi (pin VCC) y la potencia de los servos por el bornero (5 V del
  UBEC). Son dos alimentaciones distintas: no las unas.
- Cuando todo esté conectado, el siguiente paso es calibrar los servos con la GUI: guía con capturas en
  [`docs/robot_real/`](../robot_real/README.md#4-calibrar-los-servos).

## Paso 4 · HC-SR04, botón y LEDs

- **HC-SR04:** el ECHO sale a 5 V y el GPIO de la Pi solo aguanta 3.3 V. Siempre con el divisor:
  `ECHO ──[1 kΩ]──┬── GPIO24 (pin 18)`, y del mismo punto `──[2 kΩ]── GND`. Si no tienes de 2 kΩ, dos de 1 kΩ en
  serie. Detalle en [`stair_climber_sensors`](../../stair_climber_sensors/README.md#cableado).
- **Botón:** pulsador entre GPIO17 (pin 11) y GND (pin 9), sin resistencia (se usa la interna de la Pi).
- **LEDs:** pata larga (+) hacia la resistencia de 330 Ω y el GPIO; pata corta (−) a GND (pin 39).

## Antes de enchufar la batería

1. Jumper del UBEC en **5.0 V**. **Nunca en 7.4 V**: quemaría los servos.
2. Comprueba con el polímetro, sin nada conectado, que el UBEC da 5 V y el convertidor da 5 V.
3. Todos los **GND unidos**: batería, UBEC, convertidor, PCA9685 y Raspberry.
4. Empalmes soldados, siempre con **termorretráctil**. Un + y un − pelados que se toquen con la LiPo hacen
   cortocircuito.
5. Nada de 5 V en los GPIO: el ECHO del HC-SR04, siempre por el divisor.
6. La batería se carga fuera del robot, con su cargador y el cable de balanceo. Por debajo de unos 7 V el UBEC se
   apaga: cárgala antes de cada prueba.

Para comprobar que la Pi ve la PCA9685: `i2cdetect -y 1` (paquete `i2c-tools`) tiene que mostrar `40`.

## Qué usa el código

| Conexión | Dónde está en el código | Estado |
|---|---|---|
| PCA9685 en `/dev/i2c-1`, dirección 0x40, canales 0-5 | `stair_climber_description/config/servos.yaml` | Implementado (`robot.launch.py`) |
| HC-SR04 en GPIO23 (TRIG) / GPIO24 (ECHO) | `stair_climber_sensors` (`trig_gpio`, `echo_gpio`) | Implementado |
| LEDs rojo (GPIO22) y verde (GPIO27) | `stair_climber_sensors`, `hc_sr04.launch.py monitor:=true` (prueba en banco) | Implementado solo para la prueba del sensor |
| Botón (GPIO17) y LED amarillo (GPIO5) | — | Sin código todavía (interfaz de inicio/parada) |
| Cámara (CSI) | `camera_ros` (`robot_sensors.launch.py`) | Implementado |

## Archivos

| Archivo | Qué es |
|---|---|
| `esquema_conexiones.pdf` | Esquema original del equipo (4 páginas) |
| `potencia.png`, `senales.png` | Recortes de las páginas 1 y 2 del PDF |
| `gpio_rpi3b.png`, `pca9685_servos.png` | Figuras generadas con `generar_figuras.py` (matplotlib) |
| [`arduino_mega_calibracion.pdf`](arduino_mega_calibracion.pdf) | Montaje de los servos sin la Raspberry, con una Arduino Mega 2560: cableado Mega → PCA9685, qué servo va en cada canal y paso a paso. Lo genera `generar_pdf_arduino.py` |
