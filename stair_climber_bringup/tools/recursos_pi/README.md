# Recursos de la Raspberry Pi: medir y optimizar

Dos herramientas para la Pi 3B del robot. El informe con las mediciones del 2026-12-18 y las conclusiones está en
[`docs/robot_real/recursos_pi/`](../../../docs/robot_real/recursos_pi/README.md).

## `medir.py`: CPU, RAM y temperatura mientras corre algo

Solo la biblioteca estándar de Python 3. Cada `periodo` segundos lee `/proc` y `vcgencmd` y escribe una fila en
`<salida>/<nombre>.csv`. Al acabar imprime un resumen: CPU total, RAM, swap, carga, temperatura, reloj de la CPU,
estado de `throttled` y la CPU y memoria de los procesos que más gastan (con el nombre del nodo ROS).

```bash
# En la Pi, con lo que se quiera medir ya en marcha (p. ej. calleja start dry_run:=true)
python3 medir.py m1_robot_parado 120 2 /root/medidas    # nombre, segundos, periodo (s), carpeta
```

- CPU en % de un núcleo: la Pi tiene 4, así que el máximo es 400 %.
- La propia medición gasta ≈ 10 % de un núcleo (sobre todo las llamadas a `vcgencmd`).
- Apunta siempre `throttled`: con subtensión (`0x50005`) la CPU va a 600 MHz y todo cuesta el doble.

## `optimizar_pi.sh`: apagar lo que el robot no usa

```bash
# En la Pi, como root y con el robot y la compilación parados
bash optimizar_pi.sh            # aplicar (se puede repetir)
bash optimizar_pi.sh --revert   # deshacer
```

| Cambio | Por qué |
|---|---|
| Desactiva `snapd` (+ socket, seeded, apparmor) | No hay ningún snap instalado |
| Desactiva `ModemManager` | No hay módem |
| Desactiva `lttng-sessiond` | Trazas de ROS 2 que no se usan |
| Desactiva `udisks2` | Automontaje de discos, no hace falta |
| Desactiva `rsyslog` | Duplica en `/var/log/syslog` todo lo del journal (el log del robot: `calleja logs`) |
| Desactiva `fwupd` y `fwupd-refresh.timer` | Actualizaciones de firmware |
| Desactiva `unattended-upgrades` y los timers `apt-daily`, `apt-daily-upgrade`, `man-db`, `motd-news` | Tareas de fondo que se despiertan solas |
| **Enmascara** `apt-daily.service` y `apt-daily-upgrade.service` | El 2026-12-18 `apt-daily` arrancó solo en mitad de una medida y se comió un núcleo entero varios minutos. Para actualizar: `apt update && apt upgrade` a mano |
| `touch /etc/cloud/cloud-init.disabled` | cloud-init solo configura el primer arranque; la red ya la lleva NetworkManager |
| Journal ≤ 200 MB (`/etc/systemd/journald.conf.d/calleja.conf`) | Ocupaba 830 MB en la SD |
| `ros2 daemon stop` | El daemon de la CLI de ROS (≈ 65 MB) se queda vivo tras cualquier `ros2 topic ...`; vuelve solo si hace falta |

No desinstala nada. Aplicado en la Pi el 2026-12-18 y comprobado con un reinicio (arranca en 45 s, sin servicios
fallidos, red y servicios de Calleja activos).
