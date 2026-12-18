#!/bin/bash
# calleja-netwatch: vigilante del Wi-Fi de la Pi (servicio calleja-netwatch.service, como root).
# Cada 10 s:
#  - wlan0 no disponible durante DEV_FAIL_S -> recarga el driver brcmfmac (cuelgue del chip de la Pi);
#  - conectado a una red pero sin llegar ni al gateway ni a internet durante GW_FAIL_S -> pasa a la siguiente red
#    conocida visible (por prioridad); si no hay otra, apaga y enciende la radio;
#  - sin red durante RETRY_S (desconectado o atascado "conectando", p. ej. eduroam con poca señal que no termina el
#    802.1X) -> activa a mano las redes conocidas visibles por turnos, de más a menos prioridad. Así una red de más
#    prioridad que se ve pero no funciona no bloquea las demás (2026-12-17: con eduroam en prioridad máxima). Además,
#    si el 802.1X de eduroam caduca, NetworkManager lo da por "no-secrets" y bloquea su autoconexión hasta que alguien
#    lo active a mano (2026-12-16);
#  - sin red durante NOCONN_AP_S -> levanta la red de rescate Calleja-AP (10.42.0.1) con calleja-ap (hostapd; el modo
#    AP de NetworkManager no dejaba asociarse a los clientes con el brcmfmac de la Pi 3B, 2026-12-16). NOCONN_AP_S=0 la
#    desactiva;
#  - en Calleja-AP sin nadie conectado durante AP_IDLE_S -> la baja y NetworkManager vuelve a buscar las redes conocidas
#    (si hay alguien conectado, se queda en Calleja-AP).
# Log: journalctl -u calleja-netwatch
IF=${IF:-wlan0}
AP=${AP:-Calleja-AP}
NOCONN_AP_S=${NOCONN_AP_S:-120}  # 0 = sin red de rescate
AP_IDLE_S=${AP_IDLE_S:-180}
GW_FAIL_S=${GW_FAIL_S:-120}
DEV_FAIL_S=${DEV_FAIL_S:-60}
RETRY_S=${RETRY_S:-60}
DT=10
noconn=0; apidle=0; gwfail=0; devfail=0; retry=0; turn=0
log() { echo "$*"; }

# Perfiles Wi-Fi conocidos (sin la red de rescate) cuyo SSID se ve ahora, de más a menos prioridad (uno por línea).
visible_by_prio() {
  local seen; seen=$(nmcli -t -f SSID dev wifi list ifname "$IF" --rescan yes 2>/dev/null | sed 's/\\:/:/g')
  nmcli -t -f NAME,TYPE con show | awk -F: '$2=="802-11-wireless"{print $1}' | while read -r c; do
    [ "$c" = "$AP" ] && continue
    ssid=$(nmcli -g 802-11-wireless.ssid con show "$c" 2>/dev/null)
    prio=$(nmcli -g connection.autoconnect-priority con show "$c" 2>/dev/null)
    grep -qxF "$ssid" <<< "$seen" && echo "${prio:-0} $c"
  done | sort -rn | cut -d' ' -f2-
}

# Activa la red número $turn (módulo) de las visibles, saltando $1 (la actual); avanza el turno.
try_next() {
  local skip=$1 list n c
  list=$(visible_by_prio | grep -vxF "$skip")
  n=$(echo "$list" | grep -c .)
  [ "$n" -eq 0 ] && return 1
  c=$(echo "$list" | sed -n "$(( turn % n + 1 ))p")
  turn=$((turn + 1))
  log "Activo '$c' a mano (redes visibles: $(echo $list))"
  nmcli --wait 90 con up "$c" >/dev/null 2>&1 || log "'$c' falló"
  return 0
}

while sleep $DT; do
  # Red de rescate levantada (wlan0 está fuera de NetworkManager mientras tanto)
  if calleja-ap status >/dev/null 2>&1; then
    if iw dev "$IF" station dump 2>/dev/null | grep -q '^Station'; then apidle=0; else apidle=$((apidle + DT)); fi
    if [ $apidle -ge $AP_IDLE_S ]; then
      log "$AP sin clientes durante ${apidle}s: vuelvo a buscar redes conocidas"
      calleja-ap down
      apidle=0; noconn=0; retry=0
    fi
    continue
  fi

  line=$(nmcli -t -f DEVICE,STATE,CONNECTION dev 2>/dev/null | grep "^$IF:")
  st=$(echo "$line" | cut -d: -f2)
  con=$(echo "$line" | cut -d: -f3-)

  if [ "$st" = "unmanaged" ]; then
    # Sin la red de rescate, wlan0 nunca debe quedar fuera de NetworkManager (p. ej. si calleja-ap se cortó a medias)
    log "$IF fuera de NetworkManager sin $AP: lo devuelvo"
    calleja-ap down
    continue
  fi
  if [ -z "$line" ] || [ "$st" = "unavailable" ]; then
    devfail=$((devfail + DT))
    if [ $devfail -ge $DEV_FAIL_S ]; then
      log "$IF no disponible ($st) durante ${devfail}s: recargo brcmfmac"
      modprobe -r brcmfmac; sleep 2; modprobe brcmfmac
      devfail=0
    fi
    continue
  fi
  devfail=0

  if [ "$st" = "connected" ]; then
    noconn=0; retry=0; turn=0
    gw=$(ip -4 route show default dev "$IF" | awk '{print $3; exit}')
    if { [ -n "$gw" ] && ping -c1 -W2 "$gw" >/dev/null 2>&1; } || ping -c1 -W2 1.1.1.1 >/dev/null 2>&1 \
       || ping -c1 -W2 8.8.8.8 >/dev/null 2>&1; then
      gwfail=0
    else
      gwfail=$((gwfail + DT))
      if [ $gwfail -ge $GW_FAIL_S ]; then
        log "En '$con' sin gateway ni internet durante ${gwfail}s: paso a otra red"
        if ! try_next "$con"; then
          log "No veo otra red conocida: reinicio la radio"
          nmcli radio wifi off; sleep 3; nmcli radio wifi on
        fi
        gwfail=0
      fi
    fi
  else
    noconn=$((noconn + DT)); retry=$((retry + DT))
    if [ $retry -ge $RETRY_S ]; then
      retry=0
      log "Sin red durante ${noconn}s ($st${con:+, $con})"
      try_next "" || log "No veo ninguna red conocida"
    fi
    if [ "$NOCONN_AP_S" -gt 0 ] && [ $noconn -ge $NOCONN_AP_S ]; then
      log "Sin red conocida durante ${noconn}s ($st): levanto $AP"
      calleja-ap up || log "No se pudo levantar $AP"
      noconn=0; apidle=0
    fi
  fi
done
