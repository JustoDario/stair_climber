#!/bin/bash
# setup_red_pi.sh: red de la Raspberry Pi 3B de Calleja (Ubuntu 24.04 Server). Ejecutar como root en la Pi, desde la
# carpeta con secrets.env (ver secrets.env.example), eduroam-ca.pem, calleja-netwatch.sh y calleja-ap.sh. Documentación:
# docs/red_pi/README.md.
#
#   ./setup_red_pi.sh check     estado actual (no cambia nada)
#   ./setup_red_pi.sh install   paquetes, perfiles de NetworkManager, vigilante, SSH, hostname (no toca la red activa)
#   ./setup_red_pi.sh switch    pasa netplan de systemd-networkd a NetworkManager. Corta la sesión SSH por el cable:
#                               lanzarlo con  systemd-run --unit calleja-switch ./setup_red_pi.sh switch
#   ./setup_red_pi.sh rollback  vuelve a la configuración de netplan anterior (copia en /root/netplan-backup)
#   ./setup_red_pi.sh edu-plain lee la contraseña de eduroam por stdin, la guarda (en claro, solo root) y activa
#                               la autoconexión. Desde el portátil, sin que se vea:
#     nmcli -s -g 802-1x.password con show eduroam | ssh root@<pi> /root/red_pi/setup_red_pi.sh edu-plain
set -euo pipefail
shopt -s nullglob
cd "$(dirname "$(readlink -f "$0")")"
source ./secrets.env
ETH=$(ls /sys/class/net | grep -E '^(eth|en)' | head -1)
WIFI=wlan0
BK=/root/netplan-backup

nm_wifi() {  # nombre ssid prioridad psk
  nmcli con delete "$1" >/dev/null 2>&1 || true
  nmcli con add type wifi ifname "$WIFI" con-name "$1" ssid "$2" \
    wifi-sec.key-mgmt wpa-psk wifi-sec.psk "$4" \
    connection.autoconnect yes connection.autoconnect-priority "$3" connection.autoconnect-retries 0 \
    wifi.powersave 2 ipv6.method auto >/dev/null
  echo "perfil $1 (prioridad $3)"
}

case "${1:-}" in
check)
  cat /proc/device-tree/model; echo; lsb_release -ds; uname -r
  hostnamectl hostname; ip -br addr
  ls -la /etc/netplan/; systemctl is-active systemd-networkd NetworkManager ssh tailscaled 2>/dev/null || true
  iw dev 2>/dev/null | grep -E 'Interface|type' || true
  ;;

install)
  export DEBIAN_FRONTEND=noninteractive
  apt-get update
  apt-get install -y network-manager avahi-daemon libnss-mdns iw curl openssh-server hostapd dnsmasq-base
  systemctl mask hostapd  # solo lo arranca calleja-ap
  command -v tailscale >/dev/null || curl -fsSL https://tailscale.com/install.sh | sh

  # Sin ahorro de energía en el Wi-Fi (en la Pi causa cortes y latencia en SSH).
  printf '[connection]\nwifi.powersave=2\n' > /etc/NetworkManager/conf.d/20-calleja-wifi-powersave.conf
  # cloud-init no debe reescribir la red en cada arranque.
  echo 'network: {config: disabled}' > /etc/cloud/cloud.cfg.d/99-disable-network-config.cfg
  # Dominio regulatorio España (canales 1-13 de 2.4 GHz).
  grep -q 'cfg80211.ieee80211_regdom' /boot/firmware/cmdline.txt || \
    sed -i '1 s/$/ cfg80211.ieee80211_regdom=ES/' /boot/firmware/cmdline.txt

  # Perfiles Wi-Fi (el del cable se crea en switch, para no quitarle eth0 a systemd-networkd a mitad del setup).
  nm_wifi robotech "$ROBOTECH_SSID" 30 "$ROBOTECH_PSK"
  nm_wifi hotspot "$HOTSPOT_SSID" 20 "$HOTSPOT_PSK"

  # eduroam (URJC): PEAP/MSCHAPv2, CA del instalador oficial (cat.eduroam.org) y solo servidores *.urjc.es.
  # NetworkManager no acepta la contraseña como hash NT (probado el 2026-12-16): va en claro, en /etc/netplan (600).
  # Sin EDU_PASSWORD el perfil se crea sin contraseña y sin autoconexión: luego, edu-plain.
  # auth-timeout 90 s (por defecto 25): el 2026-12-16 el TLS de PEAP no terminaba en 25 s con señal débil.
  if [ -n "${EDU_IDENTITY:-}" ]; then
    install -m 600 eduroam-ca.pem /etc/NetworkManager/eduroam-ca.pem
    nmcli con delete eduroam >/dev/null 2>&1 || true
    nmcli con add type wifi ifname "$WIFI" con-name eduroam ssid eduroam \
      wifi-sec.key-mgmt wpa-eap 802-1x.eap peap 802-1x.phase2-auth mschapv2 \
      802-1x.identity "$EDU_IDENTITY" 802-1x.anonymous-identity "$EDU_ANON" \
      802-1x.ca-cert /etc/NetworkManager/eduroam-ca.pem 802-1x.domain-suffix-match urjc.es \
      802-1x.password-flags 0 802-1x.auth-timeout 90 \
      connection.autoconnect no connection.autoconnect-priority 40 connection.autoconnect-retries 0 \
      wifi.powersave 2 >/dev/null
    if [ -n "${EDU_PASSWORD:-}" ]; then
      nmcli con modify eduroam 802-1x.password "$EDU_PASSWORD" connection.autoconnect yes
      echo "perfil eduroam (prioridad 40, la máxima)"
    else
      echo "perfil eduroam SIN contraseña: echo '<contraseña>' | ./setup_red_pi.sh edu-plain"
    fi
  fi

  nmcli con delete "$AP_SSID" >/dev/null 2>&1 || true
  nmcli con add type wifi ifname "$WIFI" con-name "$AP_SSID" ssid "$AP_SSID" \
    802-11-wireless.mode ap 802-11-wireless.band bg 802-11-wireless.channel 6 \
    wifi-sec.key-mgmt wpa-psk wifi-sec.proto rsn wifi-sec.pairwise ccmp wifi-sec.group ccmp wifi-sec.pmf disable \
    wifi-sec.psk "$AP_PSK" \
    ipv4.method shared ipv4.addresses 10.42.0.1/24 ipv6.method disabled \
    connection.autoconnect no wifi.powersave 2 >/dev/null
  echo "perfil $AP_SSID (rescate, 10.42.0.1; solo guarda SSID y clave: lo levanta calleja-ap con hostapd)"

  install -m 755 calleja-ap.sh /usr/local/sbin/calleja-ap
  # 10.42.0.1 fija en una interfaz virtual desde el arranque: DDS la anuncia aunque los nodos arranquen antes que la
  # red de rescate (sin esto el portátil no ve los nodos por Calleja-AP; 2026-12-18).
  cat > /etc/systemd/system/calleja-dummy.service <<'EOF'
[Unit]
Description=Calleja: 10.42.0.1 fija en calleja0 (DDS anuncia la IP de la red de rescate desde el arranque)
Before=calleja-status.service calleja-robot.service
After=systemd-modules-load.service

[Service]
Type=oneshot
RemainAfterExit=yes
ExecStart=/bin/sh -c "ip link show calleja0 >/dev/null 2>&1 || ip link add calleja0 type dummy; ip addr replace 10.42.0.1/32 dev calleja0; ip link set calleja0 up"
ExecStop=/bin/sh -c "ip link del calleja0 2>/dev/null || true"

[Install]
WantedBy=multi-user.target
EOF

  install -m 755 calleja-netwatch.sh /usr/local/sbin/calleja-netwatch
  cat > /etc/systemd/system/calleja-netwatch.service <<'EOF'
[Unit]
Description=Calleja: vigilante del Wi-Fi y red de rescate
After=NetworkManager.service
Requires=NetworkManager.service

[Service]
ExecStart=/usr/local/sbin/calleja-netwatch
Restart=always
RestartSec=5

[Install]
WantedBy=multi-user.target
EOF
  systemctl daemon-reload
  systemctl enable calleja-netwatch.service calleja-dummy.service

  # SSH: llave del portátil de Justo (se conservan las que ya hubiera), sin contraseña.
  mkdir -p /root/.ssh && chmod 700 /root/.ssh
  touch /root/.ssh/authorized_keys && chmod 600 /root/.ssh/authorized_keys
  grep -qF "$SSH_PUBKEY" /root/.ssh/authorized_keys || echo "$SSH_PUBKEY" >> /root/.ssh/authorized_keys
  printf 'PermitRootLogin prohibit-password\nPasswordAuthentication no\nKbdInteractiveAuthentication no\n' \
    > /etc/ssh/sshd_config.d/10-calleja.conf
  systemctl enable ssh

  # Nombre en la red local: calleja.local (avahi).
  echo 'preserve_hostname: true' > /etc/cloud/cloud.cfg.d/99-calleja-hostname.cfg   # cloud-init ponía rpi3 al arrancar
  hostnamectl set-hostname calleja
  grep -q '^127.0.1.1' /etc/hosts && sed -i 's/^127.0.1.1.*/127.0.1.1 calleja/' /etc/hosts || echo '127.0.1.1 calleja' >> /etc/hosts
  systemctl enable avahi-daemon tailscaled
  echo "install hecho. Siguiente: systemd-run --unit calleja-switch $PWD/setup_red_pi.sh switch"
  ;;

switch)
  # NetworkManager gestiona también el cable (Ubuntu deja los cableados sin gestionar si no).
  touch /etc/NetworkManager/conf.d/10-globally-managed-devices.conf
  nmcli con delete calleja-eth >/dev/null 2>&1 || true
  nmcli con add type ethernet ifname "$ETH" con-name calleja-eth connection.autoconnect yes \
    ipv4.method auto ipv4.may-fail yes ipv6.method auto >/dev/null
  echo "perfil calleja-eth ($ETH: DHCP)"
  mkdir -p "$BK"
  for f in /etc/netplan/*.yaml; do mv "$f" "$BK/"; done
  printf 'network:\n  version: 2\n  renderer: NetworkManager\n' > /etc/netplan/01-network-manager-all.yaml
  chmod 600 /etc/netplan/01-network-manager-all.yaml
  # Los perfiles que NetworkManager guardó en netplan (90-NM-*.yaml) vuelven a su sitio.
  for f in "$BK"/90-NM-*.yaml; do mv "$f" /etc/netplan/; done
  netplan generate
  systemctl disable --now systemd-networkd.service systemd-networkd.socket systemd-networkd-wait-online.service || true
  systemctl disable NetworkManager-wait-online.service || true
  systemctl restart NetworkManager
  sleep 5
  nmcli con up calleja-eth || true
  systemctl restart ssh avahi-daemon calleja-netwatch
  nmcli -t dev
  ;;

rollback)
  rm -f /etc/netplan/01-network-manager-all.yaml
  rm -f /etc/NetworkManager/conf.d/10-globally-managed-devices.conf
  for f in "$BK"/*.yaml; do case "$f" in */90-NM-*) ;; *) cp "$f" /etc/netplan/ ;; esac; done
  systemctl enable --now systemd-networkd
  netplan apply
  ;;

edu-plain)
  read -r -s pw
  nmcli con modify eduroam 802-1x.password "$pw" connection.autoconnect yes
  echo "eduroam con la contraseña en claro (/etc/netplan, solo root) y autoconexión"
  ;;

*)
  sed -n '2,12p' "$0"; exit 1 ;;
esac
