#!/bin/bash
# calleja-ap: red de rescate Calleja-AP (10.42.0.1) con hostapd + dnsmasq, como root.
# Sustituye al modo AP de NetworkManager: con el brcmfmac de la Pi 3B la red se creaba, pero los clientes se
# desasociaban al instante (motivo 17; 2026-12-16).
# Uso: calleja-ap up [--manual] | down | status
#   up     deja wlan0 fuera de NetworkManager, levanta hostapd (WPA2, canal 6) y el DHCP (10.42.0.10-50, sin
#          gateway ni DNS: el portátil no manda su tráfico de internet a la Pi)
#   down   lo para y devuelve wlan0 a NetworkManager, que vuelve a buscar las redes conocidas
#          --manual: la ha pedido una persona (calleja ap): el vigilante espera más antes de bajarla sin clientes
#   status sale con 0 si la red está levantada e imprime el modo (auto/manual) y cuántos clientes hay
# Mientras está levantada existe /run/calleja-ap/activa (contiene auto o manual): la leen calleja-netwatch,
# calleja status y robot_supervisor (LED azul en latido).
# La clave es la del perfil Calleja-AP de NetworkManager (no se guarda en otro sitio; el .conf va en /run, 600).
# Lo usa calleja-netwatch. hostapd y dnsmasq van en sus propias unidades de systemd (calleja-ap-hostapd,
# calleja-ap-dhcp): así no mueren si termina quien los lanzó (2026-12-18, con systemd-run la Pi se quedó sin red).
# Log de hostapd: /var/log/calleja-ap.log
IF=${IF:-wlan0}
PROFILE=${PROFILE:-Calleja-AP}
CH=${CH:-6}
ADDR=10.42.0.1/24
RANGE=10.42.0.10,10.42.0.50,12h
RUN=/run/calleja-ap
LOG=/var/log/calleja-ap.log

alive() { systemctl is-active --quiet calleja-ap-hostapd; }

down() {
  systemctl stop calleja-ap-dhcp calleja-ap-hostapd 2>/dev/null
  systemctl reset-failed calleja-ap-dhcp calleja-ap-hostapd 2>/dev/null
  ip addr flush dev "$IF" 2>/dev/null
  rm -rf $RUN
  nmcli dev set "$IF" managed yes
}

up() {
  alive && { echo "ya estaba levantada"; return 0; }
  local ssid psk
  ssid=$(nmcli -g 802-11-wireless.ssid con show "$PROFILE" 2>/dev/null)
  psk=$(nmcli -s -g 802-11-wireless-security.psk con show "$PROFILE" 2>/dev/null)
  [ -n "$ssid" ] && [ ${#psk} -ge 8 ] || { echo "falta el perfil $PROFILE con su clave"; return 1; }
  mkdir -p -m 700 $RUN
  # Mientras se levanta, wlan0 está fuera de NetworkManager sin hostapd: calleja-netwatch no debe "arreglarlo"
  # (2026-12-18: lo devolvía a NetworkManager, borraba el .conf y hostapd fallaba).
  date +%s > $RUN/subiendo
  (umask 077; cat > $RUN/hostapd.conf <<EOF
interface=$IF
driver=nl80211
ssid=$ssid
country_code=ES
hw_mode=g
channel=$CH
ieee80211n=1
wmm_enabled=1
auth_algs=1
wpa=2
wpa_key_mgmt=WPA-PSK
rsn_pairwise=CCMP
ieee80211w=0
wpa_passphrase=$psk
EOF
  )
  nmcli dev set "$IF" managed no
  sleep 2
  ip addr flush dev "$IF"
  ip link set "$IF" up
  systemctl reset-failed calleja-ap-hostapd calleja-ap-dhcp 2>/dev/null
  systemd-run --quiet --unit=calleja-ap-hostapd --collect hostapd -t -f $LOG $RUN/hostapd.conf
  sleep 3
  alive || { echo "hostapd no arranca (mira $LOG)"; down; return 1; }
  ip addr add $ADDR dev "$IF"
  systemd-run --quiet --unit=calleja-ap-dhcp --collect dnsmasq --keep-in-foreground --conf-file=/dev/null --port=0 \
    --interface="$IF" --bind-interfaces --except-interface=lo --dhcp-range=$RANGE --dhcp-option=3 --dhcp-option=6 \
    --dhcp-leasefile=$RUN/leases
  sleep 1
  systemctl is-active --quiet calleja-ap-dhcp || { echo "dnsmasq no arranca"; down; return 1; }
  echo "${MODE:-auto}" > $RUN/activa
  rm -f $RUN/subiendo
  echo "$ssid levantada en $IF (10.42.0.1, ${MODE:-auto})"
}

case "${1:-}" in
  up) [ "${2:-}" = "--manual" ] && MODE=manual; up ;;
  down) down ;;
  status)
    alive || exit 1
    echo "levantada ($(cat $RUN/activa 2>/dev/null || echo auto)), clientes: $(iw dev "$IF" station dump 2>/dev/null | grep -c '^Station')" ;;
  *) echo "uso: calleja-ap up [--manual] | down | status"; exit 2 ;;
esac
