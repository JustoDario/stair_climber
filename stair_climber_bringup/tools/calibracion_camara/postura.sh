#!/bin/bash
# postura.sh: el robot real en reposo, para medir la postura de la cámara con postura_live.py. En la Pi, como root:
#   postura.sh arrancar        robot.launch.py sin sensores (servos en la postura de reposo y aguantando)
#   postura.sh avanzar [s]     gatea hacia delante s segundos (2 por defecto) y para
#   postura.sh retroceder [s]  igual hacia atrás
#   postura.sh emote [nombre]  emote corto (lift_feet por defecto: levanta los pies 30 mm y los baja)
#   postura.sh parar           para el robot (los servos dejan de aguantar)
#   postura.sh estado
# Desde el portátil: ssh root@calleja ~/calleja_ws/src/stair_climber/stair_climber_bringup/tools/calibracion_camara/postura.sh arrancar
# arrancar no lanza los sensores: la cámara la usa run_stream.sh.
export HOME=${HOME:-/root} ROS_AUTOMATIC_DISCOVERY_RANGE=LOCALHOST
source /opt/ros/jazzy/setup.bash
source "$HOME/calleja_ws/install/setup.bash"
UNIT=calleja-robot
walk() {  # velocidad lineal, segundos. ros2 tarda unos s en arrancar en la Pi: cuenta desde el primer mensaje
  local log=$(mktemp)
  ros2 topic pub -r 10 /cmd_vel geometry_msgs/msg/Twist "{linear: {x: $1}}" > "$log" 2>&1 &
  local pid=$!
  for i in $(seq 100); do grep -q 'publishing #1' "$log" && break; sleep 0.2; done
  sleep "$2"; kill -INT $pid; wait $pid 2>/dev/null
  echo "$(grep -c 'publishing #' "$log") mensajes; parado (cmd_vel deja de llegar: la locomoción para en 0.6 s)"
  rm -f "$log"
}
case "${1:-estado}" in
arrancar)
  systemctl is-active -q $UNIT && { echo "ya está en marcha"; exit 0; }
  systemctl reset-failed $UNIT 2>/dev/null
  systemd-run --unit $UNIT --setenv=HOME=$HOME --setenv=ROS_AUTOMATIC_DISCOVERY_RANGE=LOCALHOST \
    bash -c "source /opt/ros/jazzy/setup.bash; source $HOME/calleja_ws/install/setup.bash; \
             exec ros2 launch stair_climber_bringup robot.launch.py sensors:=false" > /dev/null
  echo -n "arrancando"
  for i in $(seq 60); do
    if [ "$(journalctl -u $UNIT --since "-3min" --no-pager | grep -c 'Configured and activated')" -ge 2 ]; then
      echo " | listo: servos activos en la postura de reposo"; exit 0
    fi
    systemctl is-active -q $UNIT || { echo " | ha fallado:"; journalctl -u $UNIT -n 20 --no-pager; exit 1; }
    echo -n "."; sleep 2
  done
  echo " | no ha terminado en 2 min: journalctl -u $UNIT"; exit 1 ;;
avanzar) walk 0.5 "${2:-2}" ;;
retroceder) walk -0.5 "${2:-2}" ;;
emote) timeout 30 ros2 action send_goal /stair_climber/execute_emote lsrc_interfaces/action/ExecuteEmote \
    "{emote_name: ${2:-lift_feet}}" | grep -iE 'accepted|rejected|status|success' ;;
parar) systemctl stop $UNIT; echo "parado (servos sin aguantar)" ;;
estado) systemctl is-active $UNIT; journalctl -u $UNIT -n 5 --no-pager | cut -c1-160 ;;
*) sed -n 2,10p "$0"; exit 1 ;;
esac
