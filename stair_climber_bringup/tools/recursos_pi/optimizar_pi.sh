#!/bin/bash
# Turns off, on the robot's Raspberry Pi, the services the robot does not use, so that they do not take CPU, RAM or
# disk while it runs. Idempotent. Run it as root on the Pi, with the robot stopped:
#   bash optimizar_pi.sh            apply
#   bash optimizar_pi.sh --revert   undo (everything back to the Ubuntu defaults)
# What each change does and why: README.md of this folder.
set -e
[ "$(id -u)" = 0 ] || { echo "optimizar_pi.sh: hay que ejecutarlo como root" >&2; exit 1; }

SERVICES="snapd.service snapd.socket snapd.seeded.service snapd.apparmor.service ModemManager.service
lttng-sessiond.service unattended-upgrades.service udisks2.service rsyslog.service fwupd.service"
TIMERS="apt-daily.timer apt-daily-upgrade.timer man-db.timer motd-news.timer fwupd-refresh.timer"
JOURNAL_CONF=/etc/systemd/journald.conf.d/calleja.conf
# apt (download and install updates): masked, so that nothing starts it in the middle of a run (on 2026-12-18 it
# started by itself and took a whole core for minutes). Update by hand: apt update && apt upgrade.
MASKED="apt-daily.service apt-daily-upgrade.service"

if [ "$1" = "--revert" ]; then
  systemctl unmask $MASKED
  systemctl enable $SERVICES $TIMERS 2>/dev/null || true
  systemctl start snapd.socket ModemManager lttng-sessiond unattended-upgrades udisks2 rsyslog $TIMERS || true
  rm -f /etc/cloud/cloud-init.disabled "$JOURNAL_CONF"
  systemctl restart systemd-journald
  echo "optimizar_pi.sh: deshecho"
  exit 0
fi

if systemctl is-active -q calleja-robot calleja-build 2>/dev/null; then
  echo "optimizar_pi.sh: para antes el robot y la compilación (calleja stop / calleja build stop)" >&2
  exit 1
fi

# Services and timers: disable (do not start at boot) and stop now. Nothing is uninstalled.
systemctl disable --now $SERVICES $TIMERS 2>/dev/null || true
systemctl stop $MASKED 2>/dev/null || true
systemctl mask $MASKED

# cloud-init only configures the first boot: with this file it does nothing (network and users are already set up).
touch /etc/cloud/cloud-init.disabled

# Journal: at most 200 MB on the SD card (it had grown to 830 MB); the robot log is in it (calleja logs).
mkdir -p "$(dirname "$JOURNAL_CONF")"
printf '[Journal]\nSystemMaxUse=200M\n' > "$JOURNAL_CONF"
systemctl restart systemd-journald
journalctl --vacuum-size=200M >/dev/null 2>&1 || true

# The ros2 CLI daemon (≈ 65 MB) stays alive after any `ros2 topic|node ...`; it starts again by itself when needed.
if [ -r /opt/ros/jazzy/setup.bash ]; then
  (source /opt/ros/jazzy/setup.bash && ros2 daemon stop >/dev/null 2>&1) || true
fi

echo "optimizar_pi.sh: listo. Servicios en marcha:"
systemctl list-units --type=service --state=running --no-legend --no-pager | awk '{print "  " $1}'
