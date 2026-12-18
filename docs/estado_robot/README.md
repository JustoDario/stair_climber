# Estado del robot: qué tiene que publicar un controller

Contrato para **cualquier controller** de Calleja (comportamiento autónomo: subir la escalera, esquivar el tubo...)
para que su estado se vea en los **LEDs**, en el **log** y en `ros2 topic echo`, sin tocar los LEDs ni el
supervisor. Si un controller cumple esto, los LEDs lo muestran solos.

```
 sensores, servos, red, Pi, ROS ──► robot_supervisor ──► /diagnostics, /robot_status ──┐
                                    (stair_climber_supervisor)                         ├──► status_leds ──► LEDs V/R/A
 controller (manager) ──────────────► /calleja/behavior_state ─────────────────────────┘   (stair_climber_leds)
```

- **`robot_supervisor`** vigila lo general (¿llegan los sensores? ¿están los servos? ¿hay red? ¿se ha caído un
  nodo?). El controller **no** tiene que publicar nada de eso.
- **El controller** solo dice **qué está haciendo** y, si se rinde, **por qué**.

## 1. El topic

| | |
|---|---|
| Topic | **`/calleja/behavior_state`** (los dos managers publican `~/state`, remapeado aquí en sus launch) |
| Tipo | `std_msgs/msg/String` |
| QoS | `rclcpp::QoS(1).reliable().transient_local()` (el último estado le llega a quien se conecte tarde) |
| Cuándo | **en cada cambio de estado** y **al arrancar** (primer estado). No hace falta repetirlo |
| Formato | `"ESTADO: motivo"` o `"ESTADO(n): motivo"` |

```cpp
// En el constructor
state_pub_ = create_publisher<std_msgs::msg::String>("/calleja/behavior_state",
                                                     rclcpp::QoS(1).reliable().transient_local());

void set_state(State s, const std::string & why)
{
  state_ = s;
  std_msgs::msg::String msg;
  msg.data = std::string(name(s)) + ": " + why;          // p. ej. "APPROACH: riser at 0.30 m"
  state_pub_->publish(msg);
  if (s == State::FAILED) {RCLCPP_ERROR(get_logger(), "%s", msg.data.c_str());}
  else {RCLCPP_INFO(get_logger(), "%s", msg.data.c_str());}
}
```

Si el controller ya publica en `~/state` (como `stairclimber_vision`), basta con remapearlo en su launch:
`remappings=[('~/state', '/calleja/behavior_state')]`, o añadir su topic a `controller_state_topics` en
`stair_climber_leds/config/status_leds.yaml`.

Cuando el nodo del controller se cierra, los LEDs lo notan solos (el topic se queda sin publicadores) y vuelven a
reposo. No hace falta publicar nada al salir.

## 2. Los nombres de estado (lo que ven los LEDs)

Usar **estos nombres** (o que contengan estas palabras) para que los LEDs sepan qué mostrar. El motivo (después de
`:`) es libre: es lo que se lee en el log.

| Estado | Cuándo usarlo | LEDs |
|---|---|---|
| `WAIT_START` | Esperando a los sensores / a la orden de empezar | verde rápido |
| `MEASURE` | Parado, midiendo (cámara, sonar) | verde lento + azul fijo |
| Con `TURN`, `ALIGN` o `LOOK` en el nombre, o que empiece por `FACE`, o `CORRECT` | Girando | verde lento + azul alternando |
| Empieza por `CLIMB` (`CLIMB`, `CLIMB_WAIT`...) | Subiendo un peldaño o preparándose para subir | verde rápido + azul fijo |
| `STOPPED` | Parado por el usuario (botón, cuando exista) | rojo lento |
| `DONE` / `DONE(n)` | Terminado. **n = peldaños subidos** | verde fijo + azul n parpadeos |
| `FAILED` / `FAILED(n)` | Se rinde y deja el robot parado. **n = motivo** (tabla de abajo) | rojo fijo + azul n parpadeos |
| Cualquier otro (`APPROACH`, `BACKOFF`, `SIDESTEP`...) | Moviéndose | verde lento |

`DONE`, `FAILED` y `STOPPED` son **finales**: después, el controller no debe mover el robot.

## 3. Códigos de `FAILED(n)`

Poner el número **explícito** en los controllers nuevos: `FAILED(4): riser not reached after 120 s`. Sin número,
los LEDs lo adivinan por el texto (así funcionan `stairclimber_vision` y `stairclimber_simple`).

| n | Motivo |
|---|---|
| 1 | Obstáculo: no lo encuentra o no puede retroceder |
| 2 | Lado bloqueado: no puede rodear |
| 3 | No consigue rodear el tubo tras varios intentos |
| 4 | Contrahuella: no la alcanza o no la ve |
| 5 | Subida: el emote falla, se rechaza o termina sin subir |
| 6 | Huella: no puede avanzar sobre el peldaño |
| 7 | Otro (sin código) |
| 8-9 | Libres para controllers nuevos (documentarlos aquí) |

## 4. Lo que NO tiene que hacer el controller

- **No** tocar los GPIO de los LEDs (los usa `status_leds`).
- **No** comprobar la red, la temperatura, etc. (lo hace `robot_supervisor`).
- Sí **debe** parar el robot si deja de recibir sus sensores (como `sensor_timeout_s` de los managers): el
  supervisor solo avisa, no para nada.

## 5. Cómo verlo

```bash
ros2 topic echo /calleja/behavior_state      # qué hace el controller
ros2 topic echo /robot_status                # resumen del supervisor: "OK" o "ERROR: ... | AVISO: ..."
ros2 topic echo /diagnostics                 # detalle de cada comprobación (calleja/sonar, calleja/wifi...)
ros2 run rqt_robot_monitor rqt_robot_monitor # lo mismo en una ventana (en el portátil, con ROS en red)
```

En la Pi, el supervisor y los LEDs **corren siempre** desde que se enciende (servicio `calleja-status`): no hay que
lanzarlos. Saben si el robot está parado, en marcha (y en qué modo), caído o compilando por el lanzador `calleja`
([`robot/README.md`](../../stair_climber_bringup/robot/README.md#supervisor-y-leds-siempre-activos-calleja-status)).
Log: `calleja leds log -f`.

Tabla completa de los LEDs: [`stair_climber_leds/README.md`](../../stair_climber_leds/README.md). Qué comprueba el
supervisor: [`stair_climber_supervisor/README.md`](../../stair_climber_supervisor/README.md).
