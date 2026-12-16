#!/bin/bash
# calleja-netwatch: vigilante del Wi-Fi de la Pi (servicio calleja-netwatch.service, como root).
# Cada 10 s:
#  - wlan0 no disponible durante DEV_FAIL_S -> recarga el driver brcmfmac (cuelgue del chip de la Pi);
#  - conectado a una red pero sin llegar ni al gateway ni a internet durante GW_FAIL_S -> apaga y enciende la radio
#    (NetworkManager vuelve a elegir red por prioridad);
#  - sin red durante NOCONN_AP_S -> levanta la red de rescate Calleja-AP (10.42.0.1). Desactivado por defecto
#    (NOCONN_AP_S=0): en la Pi 3B con Ubuntu 24.04 el AP se crea, pero los clientes no consiguen asociarse (2026-12-16);
#  - en Calleja-AP sin nadie conectado durante AP_IDLE_S -> la baja y NetworkManager vuelve a buscar las redes conocidas.
# Log: journalctl -u calleja-netwatch
IF=${IF:-wlan0}
AP=${AP:-Calleja-AP}
NOCONN_AP_S=${NOCONN_AP_S:-0}    # 0 = sin red de rescate
AP_IDLE_S=${AP_IDLE_S:-180}
GW_FAIL_S=${GW_FAIL_S:-180}
DEV_FAIL_S=${DEV_FAIL_S:-60}
DT=10
noconn=0; apidle=0; gwfail=0; devfail=0
log() { echo "$*"; }

while sleep $DT; do
  line=$(nmcli -t -f DEVICE,STATE,CONNECTION dev 2>/dev/null | grep "^$IF:")
  st=$(echo "$line" | cut -d: -f2)
  con=$(echo "$line" | cut -d: -f3-)

  if [ -z "$line" ] || [ "$st" = "unavailable" ] || [ "$st" = "unmanaged" ]; then
    devfail=$((devfail + DT))
    if [ $devfail -ge $DEV_FAIL_S ]; then
      log "$IF no disponible ($st) durante ${devfail}s: recargo brcmfmac"
      modprobe -r brcmfmac; sleep 2; modprobe brcmfmac
      devfail=0
    fi
    continue
  fi
  devfail=0

  if [ "$con" = "$AP" ]; then
    if iw dev "$IF" station dump 2>/dev/null | grep -q '^Station'; then apidle=0; else apidle=$((apidle + DT)); fi
    if [ $apidle -ge $AP_IDLE_S ]; then
      log "$AP sin clientes durante ${apidle}s: vuelvo a buscar redes conocidas"
      nmcli con down "$AP"
      apidle=0; noconn=0
    fi
  elif [ "$st" = "connected" ]; then
    noconn=0
    gw=$(ip -4 route show default dev "$IF" | awk '{print $3; exit}')
    if { [ -n "$gw" ] && ping -c1 -W2 "$gw" >/dev/null 2>&1; } || ping -c1 -W2 1.1.1.1 >/dev/null 2>&1 \
       || ping -c1 -W2 8.8.8.8 >/dev/null 2>&1; then
      gwfail=0
    else
      gwfail=$((gwfail + DT))
      if [ $gwfail -ge $GW_FAIL_S ]; then
        log "En '$con' sin gateway ni internet durante ${gwfail}s: reinicio la radio"
        nmcli radio wifi off; sleep 3; nmcli radio wifi on
        gwfail=0
      fi
    fi
  else
    noconn=$((noconn + DT))
    if [ "$NOCONN_AP_S" -gt 0 ] && [ $noconn -ge $NOCONN_AP_S ]; then
      log "Sin red conocida durante ${noconn}s ($st): levanto $AP"
      nmcli con up "$AP" || log "No se pudo levantar $AP"
      noconn=0; apidle=0
    fi
  fi
done
