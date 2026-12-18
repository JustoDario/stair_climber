# Raspberry Pi del robot Calleja: reglas antes de ejecutar NADA

La instala `install.sh` en `/root/CLAUDE.md` (fuente en el repo: `stair_climber_bringup/robot/reglas_pi.md`).
Son para personas y para agentes de IA (Claude, Codex...). En la Pi pueden trabajar varios a la vez por SSH y es
una Pi 3B con 1 GB de RAM: dos cosas pesadas a la vez la saturan, y dos programas que mandan a la PCA9685 hacen que
fallen los servos (pasó en la escalera el 2026-12-16).

## 1. Mira antes de lanzar

```bash
calleja status     # robot, grabación, compilación, procesos del robot y carga
calleja busy       # resumen de lo que ocupa la Pi ("la Pi está libre" si nada)
```

Cada `ssh root@calleja ...` imprime por stderr `=== calleja: la Pi está OCUPADA ===` con lo que hay en marcha.
**Si lo ves, no lances nada que choque con eso**: espera, o pregunta a la persona que lo lanzó (sale en el aviso).
Para que se sepa quién eres: `export CALLEJA_WHO="<nombre> (<tarea>)"` antes de `calleja start|tune|climb|build`.

## 2. Qué se puede hacer a la vez

| En marcha | Se puede | NO se puede |
|---|---|---|
| Robot (`calleja start` / `tune` / `climb`) | `calleja teleop`, `emote`, `bag`, `check`, `auto`, `grabar`, `play` (solo con `calleja start`; se excluyen entre sí y con `teleop`), leer topics | compilar, calibrar servos, otro `ros2 launch`, otro robot |
| Compilación (`calleja build`) | leer ficheros, `git`, editar | arrancar el robot, calibrar, otra compilación |
| Calibración de servos (`servo_calibration`) | leer ficheros | arrancar el robot, compilar, otra calibración |
| Nada | lo que sea, por las órdenes de abajo | |

## 3. Cómo se hace cada cosa

- **Robot:** solo `calleja start [args]`, `calleja tune`, `calleja climb`, `calleja stop` (servicio de systemd: una instancia). Nunca
  `ros2 launch stair_climber_bringup robot.launch.py` a mano.
- **Compilar:** solo `calleja build <paquete>...` (o `all`). Va en segundo plano, una cada vez, con prioridad baja y
  `MAKEFLAGS=-j2`. Progreso: `calleja build log -f`. Nunca `colcon build` a mano. `lsrc_mov_control` tarda ≈ 20 min.
- **Calibrar servos:** primero `calleja stop`; una sola GUI; ciérrala al terminar. La post-calibración (µs) es
  `calleja calib` (cuenta como robot en marcha: va por el servicio).
- **Parar algo:** `calleja stop`, `calleja build stop`, `calleja bag stop`. Nunca `pkill -f` ni `killall` de procesos
  que no lanzaste tú.
- **Grabar:** `calleja bag start|stop` (sin la imagen en bruto, que satura la Pi).
- **Calibraciones protegidas** (subida `climb_178_real`, gait real, servos): no pulses Guardar en `calleja climb`/`tune`
  ni edites esos ficheros si no estás recalibrando a propósito. `calleja status` avisa si cambiaron.
- **Red de rescate:** `calleja ap` / `calleja ap off` cambian la red de la Pi y **cortan todas las conexiones SSH**
  (las de los demás también). Solo con permiso de quien esté usando la Pi. Si `calleja status` dice
  `red: Calleja-AP`, se entra por `ssh root@10.42.0.1` desde esa red.

## 4. Al terminar

Deja la Pi como la encontraste: para lo que lanzaste y comprueba con `calleja status` que no queda nada tuyo vivo.
Lo que cambies de la Pi (paquetes, configuración de red, ficheros fuera del repo) se apunta en el repo
(`docs/robot_real/`, `docs/red_pi/`, `/root/calleja_ws/README.md`).
