# Reglas del proyecto (stair_climber / "Calleja")

Reglas obligatorias para todos los integrantes del grupo y para cualquier agente de IA
que trabaje en este repositorio. Si una regla molesta, se cambia en este archivo mediante
PR, no se ignora.

## 1. Flujo de trabajo con git

1. `main` siempre compila y pasa la CI. Nadie hace push directo a `main`.
2. Cada tarea va en una rama propia: `feat/<tema>`, `fix/<tema>`, `docs/<tema>`, `sim/<tema>`, `hw/<tema>`.
3. Todo entra en `main` mediante Pull Request, con la CI en verde y la revisión de al menos
   **otro** integrante del grupo.
4. Commits pequeños y con mensaje descriptivo en imperativo
   (`Add gz_ros2_control config for leg joints`, `Fix missing inertial in left femur`).
5. Cada integrante hace commit con **su propia cuenta de GitHub** (nombre y email reales configurados
   en `git config`). El historial de git es la evidencia para el informe de autoevaluación.

## 2. Agentes de IA (Claude, Copilot, ChatGPT, Cursor, ...)

1. Los agentes de IA **no figuran como autores ni colaboradores**: nada de líneas
   `Co-Authored-By: <IA>`, ni "Generated with ...", ni commits con emails de IA. La CI lo comprueba
   y falla si los encuentra.
2. El autor del commit es la persona que ha revisado y entiende el cambio. Si no lo entiendes, no lo subas.
3. Los agentes no hacen commit, push ni abren PRs salvo que el integrante se lo pida explícitamente.
4. Los agentes no inventan datos físicos (masas, pares, dimensiones, resultados de tests). Si un dato
   no está medido o en un datasheet, se marca como estimado (ver regla 4.2).

## 3. Documentación (puntúa directamente en la rúbrica)

1. **Cada cambio significativo se explica en el README correspondiente** en el mismo PR:
   - cambio dentro de un paquete → `<paquete>/README.md`;
   - cambio que afecta a la instalación, al uso o a la estructura → `README.md` raíz.
   "Significativo" = nuevo launch, nodo, parámetro, topic, controlador, sensor, cambio del modelo
   físico, cambio de hardware o cambio en cómo se ejecuta algo.
2. Todo paquete ROS 2 tiene un `README.md` con: qué hace, cómo se lanza, topics/parámetros
   principales y dependencias. La CI falla si un paquete no tiene README.
3. Los README se escriben pensando en que son el **manual de usuario y de mantenimiento** que se
   entrega: comandos exactos y copiables, capturas cuando ayuden.
4. Cada integrante apunta lo que hace en [`docs/contribuciones.md`](docs/contribuciones.md)
   (fecha, tarea, PR). Sin este registro no podemos justificar el informe de autoevaluación
   (≥250 caracteres por miembro; si falta, **todo el grupo tiene un 1** en ese apartado).
5. Los ensayos (sim y real) se registran en `docs/` con fecha, condiciones y resultado,
   incluidos los fallidos: el informe técnico exige "tests realizados".

## 4. Modelo del robot y simulación

1. **Una única fuente de verdad** del robot: `stair_climber_description`. Prohibido copiar URDF o
   meshes a otros paquetes; se referencian con `package://stair_climber_description/...`.
2. Todo parámetro físico del modelo (masa, inercia, límite de articulación, par, velocidad,
   fricción, dimensiones del entorno) indica su origen en un comentario:
   `<!-- medido -->`, `<!-- datasheet: <servo> -->` o `<!-- estimado: <motivo> -->`.
3. Los nombres de joints, topics y controladores son **los mismos en simulación y en el robot real**.
   Solo cambia el plugin de hardware de `ros2_control`.
4. Unidades SI y convenciones REP-103/REP-105 (x hacia delante, z hacia arriba; `base_link`, `odom`).
5. Cualquier cambio mecánico comprueba la envolvente máxima de **25 × 25 × 25 cm**. Incumplir una
   restricción del enunciado limita la nota al 50 %.

## 5. Código

1. Stack: ROS 2 Jazzy, Gazebo Harmonic, `ros2_control`. No se usa MoveIt.
2. Nodos ROS 2 en **C++ (rclcpp)**; Python solo para launch files y scripts auxiliares.
3. Cambios mínimos y directos: nada de abstracciones que no se usen todavía.
4. Nada de rutas absolutas de vuestro PC en el código ni en los modelos.
5. No se suben `build/`, `install/`, `log/`, ficheros temporales ni binarios de más de 10 MB
   (los CAD fuente pesados van enlazados desde el README).

## 6. Integración continua (CI)

La CI (`.github/workflows/ci.yml`) se ejecuta en cada PR y en cada push a `main`:

- **hygiene**: sin atribuciones a IA en los commits, sin ficheros prohibidos ni >10 MB,
  todo paquete con README, aviso si un paquete cambia sin tocar su README.
- **build**: `rosdep install`, `colcon build` y `colcon test` sobre `ros:jazzy`.
- **urdf**: genera el URDF desde el xacro y lo valida con `check_urdf`.

Si la CI falla, el PR no se mergea. Para reproducirla en local:

```bash
cd ~/calleja_ws
rosdep install --from-paths src --ignore-src -y
colcon build --symlink-install && colcon test && colcon test-result --verbose
```
