#!/bin/bash
# Instala el lanzador del robot real en la Raspberry Pi (como root, desde esta carpeta o con su ruta):
#   sudo ./install.sh
# - calleja y calleja_env.sh en /usr/local/lib/calleja; /usr/local/bin/calleja
# - servicio calleja-robot (no arranca solo al encender)
# - servicio calleja-status (supervisor + LEDs): habilitado, arranca con la Pi
# - /etc/calleja.env (configuración local) si no existe; toma la IP de ROS_STATIC_PEERS del calleja_env.sh antiguo
# - los scripts antiguos de /root (calleja_env.sh, calleja_robot.sh, calleja_teleop.sh) pasan a /root/scripts_antiguos;
#   /root/calleja_env.sh queda como enlace al entorno nuevo
# - el .bashrc de root carga el entorno nuevo al final (orden correcto también en las terminales SSH) y, al principio,
#   avisa en cada SSH si la Pi está ocupada (calleja busy --banner)
# - /root/CLAUDE.md: reglas antes de ejecutar nada en la Pi (reglas_pi.md)
# - sin el módulo raspberrypi_hwmon (avisos de subtensión en el log del kernel; tras reiniciar)
# Se puede repetir sin problema.
set -eu
[ "$(id -u)" -eq 0 ] || { echo "install.sh: hay que ser root" >&2; exit 1; }
SRC=$(dirname "$(readlink -f "$0")")
DST=/usr/local/lib/calleja

if systemctl is-active -q calleja-robot 2>/dev/null; then
  echo "install.sh: el robot está en marcha; páralo antes con 'calleja stop'" >&2; exit 1
fi

install -d "$DST"
install -m 755 "$SRC/calleja" "$DST/calleja"
install -m 644 "$SRC/calleja_env.sh" "$DST/calleja_env.sh"
ln -sf "$DST/calleja" /usr/local/bin/calleja
install -m 644 "$SRC/calleja-robot.service" /etc/systemd/system/calleja-robot.service
install -m 644 "$SRC/calleja-status.service" /etc/systemd/system/calleja-status.service
systemctl daemon-reload
# Supervisor + LEDs: activo desde cada arranque de la Pi; se reinicia para cargar lo recién instalado
systemctl enable -q calleja-status
systemctl restart calleja-status

if [ ! -e /etc/calleja.env ]; then
  install -m 644 "$SRC/calleja.env.example" /etc/calleja.env
  old=$(grep -ho 'ROS_STATIC_PEERS=[^ #]*' /root/scripts_antiguos/calleja_env.sh /root/calleja_env.sh 2>/dev/null \
        | head -1 | cut -d= -f2)
  [ -n "$old" ] && sed -i "s|^CALLEJA_PEERS=.*|CALLEJA_PEERS=$old|" /etc/calleja.env
  echo "install.sh: creado /etc/calleja.env (CALLEJA_PEERS=${old:-vacío})"
fi

mkdir -p /root/scripts_antiguos
for f in calleja_env.sh calleja_robot.sh calleja_teleop.sh; do
  if [ -f "/root/$f" ] && [ ! -L "/root/$f" ]; then
    mv "/root/$f" "/root/scripts_antiguos/$f"; echo "install.sh: /root/$f -> /root/scripts_antiguos/"
  fi
done
ln -sf "$DST/calleja_env.sh" /root/calleja_env.sh

install -m 644 "$SRC/reglas_pi.md" /root/CLAUDE.md

# Sin los avisos "Undervoltage detected!" del kernel (decisión de Justo, 2026-12-17: la Pi tiene alimentación aparte y
# llenaban el log). Solo es cosmético: la Pi sigue bajando la CPU si la tensión cae. Se aplica al reiniciar. Para ver la
# tensión: vcgencmd get_throttled (0x0 = bien).
printf 'blacklist raspberrypi_hwmon\ninstall raspberrypi_hwmon /bin/true\n' > /etc/modprobe.d/calleja-no-undervoltage-log.conf

# Aviso en cada SSH (también sin terminal, p. ej. 'ssh root@calleja <orden>' de un agente) si la Pi está ocupada.
# Va al principio del .bashrc, antes de su 'return' para las shells no interactivas, y por stderr (no rompe scp/git).
BANNER='# calleja: aviso si la Pi está ocupada (install.sh)'
if ! grep -qF "$BANNER" /root/.bashrc; then
  { echo "$BANNER"
    echo '[ -n "${SSH_CONNECTION:-}" ] && [ -x /usr/local/bin/calleja ] && /usr/local/bin/calleja busy --banner >&2'
    cat /root/.bashrc; } > /root/.bashrc.calleja && mv /root/.bashrc.calleja /root/.bashrc
fi

MARK='# calleja: entorno del robot (install.sh)'
grep -qF "$MARK" /root/.bashrc || printf '\n%s\nsource %s/calleja_env.sh\n' "$MARK" "$DST" >> /root/.bashrc

echo "install.sh: listo. Prueba: calleja status"
