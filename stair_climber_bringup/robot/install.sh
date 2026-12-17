#!/bin/bash
# Instala el lanzador del robot real en la Raspberry Pi (como root, desde esta carpeta o con su ruta):
#   sudo ./install.sh
# - calleja y calleja_env.sh en /usr/local/lib/calleja; /usr/local/bin/calleja
# - servicio calleja-robot (no arranca solo al encender)
# - /etc/calleja.env (configuración local) si no existe; toma la IP de ROS_STATIC_PEERS del calleja_env.sh antiguo
# - los scripts antiguos de /root (calleja_env.sh, calleja_robot.sh, calleja_teleop.sh) pasan a /root/scripts_antiguos;
#   /root/calleja_env.sh queda como enlace al entorno nuevo
# - el .bashrc de root carga el entorno nuevo al final (orden correcto también en las terminales SSH)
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
systemctl daemon-reload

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

MARK='# calleja: entorno del robot (install.sh)'
grep -qF "$MARK" /root/.bashrc || printf '\n%s\nsource %s/calleja_env.sh\n' "$MARK" "$DST" >> /root/.bashrc

echo "install.sh: listo. Prueba: calleja status"
