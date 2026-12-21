# Raspberry Pi resources: measure and optimise

Two tools for the robot's Pi 3B. The report with the 2026-12-18 measurements and conclusions is in
[`docs/robot_real/recursos_pi/`](../../../docs/robot_real/recursos_pi/README.md).

## `medir.py`: CPU, RAM and temperature while something runs

Python 3 standard library only. Every `periodo` seconds it reads `/proc` and `vcgencmd` and writes a row to
`<salida>/<nombre>.csv`. At the end it prints a summary: total CPU, RAM, swap, load, temperature, CPU clock,
`throttled` state, and the CPU and memory of the heaviest processes (with the ROS node name).

```bash
# On the Pi, with whatever you want to measure already running (e.g. calleja start dry_run:=true)
python3 medir.py m1_robot_parado 120 2 /root/medidas    # name, seconds, period (s), folder
```

- CPU in % of one core: the Pi has 4, so the maximum is 400 %.
- The measurement itself costs ≈ 10 % of one core (mostly the `vcgencmd` calls).
- Always note `throttled`: under-voltage (`0x50005`) runs the CPU at 600 MHz and everything costs twice as much.

## `optimizar_pi.sh`: turn off what the robot does not use

```bash
# On the Pi, as root, with the robot and any build stopped
bash optimizar_pi.sh            # apply (can be repeated)
bash optimizar_pi.sh --revert   # undo
```

| Change | Why |
|---|---|
| Disables `snapd` (+ socket, seeded, apparmor) | No snap is installed |
| Disables `ModemManager` | There is no modem |
| Disables `lttng-sessiond` | ROS 2 tracing, unused |
| Disables `udisks2` | Disk automount, not needed |
| Disables `rsyslog` | Duplicates everything from the journal into `/var/log/syslog` (robot log: `calleja logs`) |
| Disables `fwupd` and `fwupd-refresh.timer` | Firmware updates |
| Disables `unattended-upgrades` and the `apt-daily`, `apt-daily-upgrade`, `man-db`, `motd-news` timers | Background jobs that wake up on their own |
| **Masks** `apt-daily.service` and `apt-daily-upgrade.service` | On 2026-12-18 `apt-daily` started by itself in the middle of a measurement and ate a whole core for several minutes. To update: `apt update && apt upgrade` by hand |
| `touch /etc/cloud/cloud-init.disabled` | cloud-init only configures the first boot; NetworkManager already handles the network |
| Journal ≤ 200 MB (`/etc/systemd/journald.conf.d/calleja.conf`) | It took 830 MB on the SD card |
| `ros2 daemon stop` | The ROS CLI daemon (≈ 65 MB) stays alive after any `ros2 topic ...`; it comes back by itself when needed |

It uninstalls nothing. Applied on the Pi on 2026-12-18 and checked with a reboot (boots in 45 s, no failed services,
network and Calleja services up).
