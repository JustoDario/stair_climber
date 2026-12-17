# Entorno ROS 2 de Calleja en la Raspberry Pi (para `source`, también en el .bashrc).
#
# El orden es fijo y es lo importante (fallo del 2026-12-16): ROS -> workspace -> libcamera de la Pi, la ÚLTIMA.
# La libcamera de apt (/opt/ros/jazzy/lib) tiene el IPA roto: si queda delante en LD_LIBRARY_PATH, la cámara se cuelga.
# Configuración local (IP de los peers, dominio, rutas) en /etc/calleja.env; ver calleja.env.example.

[ -r /etc/calleja.env ] && . /etc/calleja.env

export LC_ALL=C.UTF-8
source /opt/ros/jazzy/setup.bash
source "${CALLEJA_WS:-/root/calleja_ws}/install/setup.bash"
if [ -r "${LIBCAMERA_WS:-/root/libcamera_ws}/setup.bash" ]; then
  source "${LIBCAMERA_WS:-/root/libcamera_ws}/setup.bash"
fi

unset ROS_LOCALHOST_ONLY
export ROS_DOMAIN_ID="${CALLEJA_DOMAIN_ID:-42}"
export ROS_AUTOMATIC_DISCOVERY_RANGE=SUBNET
# El multicast de DDS no pasa entre Robotech (2.4 GHz) y Robotech_5G: el portátil se da por su IP (Tailscale).
if [ -n "${CALLEJA_PEERS:-}" ]; then export ROS_STATIC_PEERS="$CALLEJA_PEERS"; else unset ROS_STATIC_PEERS; fi
