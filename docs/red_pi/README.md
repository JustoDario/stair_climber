# Network and SSH access to the Raspberry Pi

With the robot assembled, the Ethernet cable cannot be plugged into the Pi, so the Pi joins Wi-Fi on its own and you
SSH into it from the laptop, **even when both are on different networks**. Set up and tested on 2026-12-16 with the
robot's Pi.

| | |
|---|---|
| Board / system | Raspberry Pi 3 Model B Rev 1.2 (Wi-Fi **2.4 GHz only**) · Ubuntu 24.04.5 Server · NetworkManager 1.46 |
| Name | `calleja` (formerly `rpi3`) |
| User | `root`, **SSH key only** (no password) |
| Log in | `ssh root@calleja` from any network, with Tailscale on the laptop |

## How to log in

```bash
ssh root@calleja          # Tailscale: works with the Pi and the laptop on different networks (eduroam, workshop, hotspot)
ssh root@calleja.local    # same network, without Tailscale (mDNS; works in the workshop, not tested on eduroam)
ssh -X root@calleja       # the same, with windows (servo calibration GUI)
```

Step-by-step guide for a new person (and their agent): [ACCESO.md](ACCESO.md).

To log in from another laptop, two things are needed:

1. **Their SSH key on the Pi:** from a laptop that already has access,
   `ssh root@calleja 'cat >> /root/.ssh/authorized_keys' < their_key.pub`.
2. **Access to the Pi in Tailscale.** The account owner shares it from https://login.tailscale.com/admin/machines (menu
   "⋯" → "Share"), and the other person installs Tailscale on their laptop
   ([instructions](https://tailscale.com/download/linux)). Without Tailscale it only works from the same network, with
   `calleja.local` or the IP.

## Architecture

```
                       ┌────────────── Internet ──────────────┐
                       │  Tailscale (coordination and relay)  │
                       └───────▲──────────────────▲───────────┘
             outgoing          │                  │   outgoing
             connections       │                  │   connections
             (UDP/443)         │                  │
┌──────────────────────────────┴──┐        ┌──────┴──────────────────┐
│ Pi "calleja"                    │        │ Laptop                  │
│ NetworkManager, by priority:    │        │ any network with        │
│  40 eduroam (PEAP/MSCHAPv2)     │        │ internet + Tailscale    │
│  30 Robotech (2.4 GHz)          │        │                         │
│  20 iPhone hotspot              │        │ ssh root@calleja        │
│ calleja-netwatch (watchdog)     │        └─────────────────────────┘
└─────────────────────────────────┘
```

1. **Wi-Fi with retries (NetworkManager).** Three profiles with priorities:
   - `eduroam` (40): the whole university. It is the first one since 2026-12-17 (Justo's decision): it is the only one
     available next to the staircase;
   - `robotech` (30): RoboTech workshop;
   - `hotspot` (20): Justo's iPhone hotspot.

   On boot, or when the network is lost, it joins the highest-priority one it sees. `autoconnect-retries 0` = retry
   forever. Wi-Fi power saving is disabled, because on the Pi it causes drops and SSH latency. If it is already
   connected to a network, NetworkManager normally does not switch by itself to a higher-priority one that appears
   later (known behaviour, not tested here). To switch by hand: `nmcli con up hotspot`.
2. **Tailscale** (Justo's account, node `calleja`, 100.78.83.15). The Pi and the laptop only open outgoing connections,
   so it works even if the network isolates the devices or blocks incoming connections. If the network blocks UDP,
   Tailscale goes over HTTPS (443) through a relay server.
3. **mDNS (avahi):** `calleja.local` on the same network.
4. **`calleja-netwatch` watchdog** (systemd service, script [`calleja-netwatch.sh`](calleja-netwatch.sh)). Every 10 s
   it checks the Wi-Fi:
   - if `wlan0` is unavailable for 60 s, it reloads the `brcmfmac` driver;
   - if it is connected but reaches neither the gateway nor the internet for 120 s, it moves to the next visible known
     network (if there is none, it turns the radio off and on);
   - if it has been without network for 60 s (disconnected or stuck "connecting"), it activates the visible known
     networks by hand **in turn**, from highest to lowest priority, every 60 s (each attempt waits up to 90 s). That way
     eduroam, which has the highest priority, does not block the others when it is visible but cannot associate
     (2026-12-17, see below). Also, when eduroam's 802.1X times out, NetworkManager treats it as "no-secrets" and blocks
     its autoconnect until someone activates it by hand, even with `autoconnect-retries` at 0 (infinite).

   Log: `journalctl -u calleja-netwatch`.
5. **`Calleja-AP` rescue network** (WPA2, channel 6, the Pi is 10.42.0.1; the key is kept with the others, outside the
   repo). It is brought up by [`calleja-ap.sh`](calleja-ap.sh) (`/usr/local/sbin/calleja-ap up [--manual]|down|status`)
   in two ways:
   - **by hand, `calleja ap`** (recommended where you know there is no network, like the Lab III staircase): see
     below;
   - **by itself:** if the Pi has been **60 s** without any known network, the watchdog brings it up. Before that it
     tries the visible networks at 30 s (each attempt waits at most what is left until 60 s).

   How it works:
   - it uses `hostapd` + `dnsmasq` (DHCP 10.42.0.10-50, no gateway or DNS) in their own systemd units
     (`calleja-ap-hostapd`, `calleja-ap-dhcp`). NetworkManager's AP mode does not work with the Pi 3B's `brcmfmac` (see
     "Trials");
   - while it is up, `/run/calleja-ap/activa` exists (`auto` or `manual`), `wlan0` is out of NetworkManager and the Pi
     does not look for other networks. With someone connected it stays like that. Without clients it is taken down
     after **180 s** (automatic) or **10 min** (`calleja ap`) and NetworkManager goes back to looking for the known
     networks. If the watchdog finds `wlan0` out of NetworkManager without the network up, it gives it back (it is not
     left without network);
   - **ROS 2:** the virtual interface `calleja0` (service `calleja-dummy`) has 10.42.0.1 from boot, before the nodes.
     That way DDS announces that IP even if the nodes started before the rescue network (without it, the laptop sees
     no node until they are restarted). The robot does not stop when the network changes;
   - **LEDs:** blue **heartbeat** (two short flashes and a pause; L20 robot stopped, L21 robot ready). The supervisor
     reports `calleja/wifi` OK with `ap` = `si`.

   **Using it by hand** (over SSH, from whatever network):

   ```bash
   calleja ap        # after 4 s the Pi brings up Calleja-AP: SSH drops
   # laptop to the Calleja-AP network (≈ 10 s), and:
   ssh root@10.42.0.1
   ros2 launch stair_climber_climb_tuner_gui climb_tuner_gui.launch.py robot_ip:=10.42.0.1   # on the laptop
   calleja ap off    # when done (SSH drops); in ≈ 1 min, ssh root@calleja over the usual network
   ```

   While the laptop is on `Calleja-AP` it has no internet (to have both: phone data over USB).
   **Why the automatic one took ≈ 7 min (2026-12-18):** the watchdog added 10 s per round, but with eduroam visible and
   unable to connect, each attempt blocked the round for up to 90 s. Now it measures with the clock.

### Why the university network is not enough

- **The Pi 3B only has 2.4 GHz Wi-Fi:** it does not see `Robotech_5G` (channel 149, 5 GHz). The workshop router also
  broadcasts `Robotech` on 2.4 GHz with the same key, and that is the one it uses.
- **eduroam** is WPA2-Enterprise and, in general, does not let one device open connections to another. That is why the
  main access is Tailscale, which only needs outgoing internet.

## Trials (2026-12-16, robot assembled, servos not connected)

| Test | Result |
|---|---|
| Pi only on eduroam, laptop on `Robotech_5G` | `ssh root@calleja` works. Tailscale connects directly over UDP (21 ms), without relay |
| Pi reboot without cable | It goes back to `Robotech` by itself (the highest priority). Reachable with `ssh root@calleja` **96 s** after the reboot, all services up |
| `ssh root@calleja.local` in the workshop (laptop on `Robotech_5G`, Pi on `Robotech`) | Works |
| eduroam with the password stored as an NT hash | **Fails**: NetworkManager sends it as text and the server rejects it (2 attempts). It is stored in plain text (see "Security") |
| eduroam with the password in plain text | Works (server `europa.urjc.es`, certificate verified), with internet access |
| eduroam next to the Lab III staircase (2026-12-16, 20:01) | **Fails**: it associates (signal 37 %) and starts PEAP, but TLS does not progress in 25 s, with under-voltage warnings on the Pi. 3 attempts and NetworkManager leaves the profile blocked ("no-secrets"): the Pi is left without network until the hotspot appears |
| eduroam with `auth-timeout` 90 s and the new watchdog (2026-12-17, another location) | Works: from hotspot to eduroam in 7 s, EAP in < 1 s, ping to the internet 25 ms, `ssh root@calleja` over Tailscale |
| eduroam from the Lab III corridor, with the robot assembled (2026-12-17, 18:51) | **Fails**: on losing `Robotech`, eduroam does not even associate ("association took too long" twice in 3 min, under-voltage warnings). At 18:54 it moves to the iPhone hotspot: it has internet, but Tailscale over mobile data and relay drops and `ssh root@calleja` does not get in. The Pi had to be rebooted on `Robotech`. Changes: eduroam to priority 40 and a watchdog that rotates between networks |
| `Calleja-AP` rescue network with NetworkManager's AP mode | **Fails**: the Pi creates the network, but the laptop cannot associate |
| `Calleja-AP` with `hostapd` + `dnsmasq` (2026-12-18, in the workshop) | Works: laptop associated on the first try (WPA2, 72 Mbit/s), 10 of 10 pings (5-18 ms), `ssh root@10.42.0.1`. Without clients, the watchdog takes it down after 180 s and the Pi goes back to eduroam. ROS 2 (domain 42, `ROS_STATIC_PEERS=10.42.0.1`): without `calleja0` the laptop sees no nodes; with `calleja0` it sees `/robot_supervisor` and `/status_leds` and receives `/robot_status`, with the nodes started before the network. With `calleja0`, ROS 2 over Tailscale keeps working. Not tested yet: the watchdog bringing it up by itself in an area without network |
| `calleja ap` / `calleja ap off` (2026-12-18, workshop, Pi on eduroam) | Works: `Calleja-AP` visible 22 s after the command, laptop connected at 29 s, `ssh root@10.42.0.1`, LEDs in heartbeat (L20), ROS 2 sees the nodes. `calleja ap off`: back on eduroam and over Tailscale 27 s later. Not tested: the automatic one at 60 s and going back after 10 min without clients |
| iPhone hotspot next to the Lab III staircase (2026-12-18, 09:40) | **Fails for the GUIs**: eduroam drops at 09:40, the Pi moves to the hotspot with a bad signal (it drops and reconnects) and the GUI with the Tailscale IP goes over mobile data and the Madrid relay: it does not connect. On the hotspot, better use the Pi's local IP (172.20.10.x) |
| iPhone hotspot ("Maximise compatibility"), laptop on `Robotech_5G` | `ssh root@calleja` works. The Pi goes out over mobile data; Tailscale goes through the relay server (Madrid), without a direct connection |

## Security

- SSH with keys only (`PasswordAuthentication no`, `PermitRootLogin prohibit-password`). Authorised keys: Justo's and
  Erik's.
- **eduroam uses a team member's personal credentials.** The password is in plain text in `/etc/netplan/90-NM-*.yaml`
  (permissions 600, root only): anyone with root on the Pi can read it. NetworkManager does not accept the hash
  format. If that password changes, it has to be updated on the Pi (see "Maintenance").
- The eduroam profile only accepts servers with a `*.urjc.es` certificate signed by the eduroam CA
  (`/etc/NetworkManager/eduroam-ca.pem`, from the [official installer](https://cat.eduroam.org)). That way another
  network called "eduroam" cannot capture the password.
- The keys are **not** in the repo: [`secrets.env.example`](secrets.env.example) says what is needed.
- The node's Tailscale key expires on 2027-06-14 unless key expiry is disabled (Tailscale panel → `calleja` →
  "Disable key expiry").

## Maintenance

```bash
ssh root@calleja
nmcli -t -f DEVICE,STATE,CONNECTION dev                  # which network it is connected to
nmcli -f IN-USE,SSID,CHAN,SIGNAL dev wifi list           # networks it sees
nmcli con up hotspot                                     # switch network by hand
nmcli con modify robotech wifi-sec.psk '<new>'           # change a key
nmcli con add type wifi ifname wlan0 con-name casa ssid '<SSID>' wifi-sec.key-mgmt wpa-psk \
  wifi-sec.psk '<key>' connection.autoconnect-priority 25 connection.autoconnect-retries 0   # new network
tailscale status                                         # Tailscale state
journalctl -u calleja-netwatch -u NetworkManager -b      # what happened since boot
```

- **New eduroam password:** from the laptop, if it already has eduroam saved, without displaying it:
  `nmcli -s -g 802-1x.password con show eduroam | ssh root@calleja /root/red_pi/setup_red_pi.sh edu-plain`.
- **DNS in the Tailscale range (2026-12-19):** some ISPs (Digi) hand out DNS servers in 100.64.0.0/10 over DHCP (e.g.
  100.90.1.1), the range Tailscale routes through its tunnel: the Pi is left without DNS, without NTP and with its
  clock behind (by hours: wrong bag and log names, and `make` may not rebuild). Symptom:
  `timedatectl show -p NTPSynchronized` = `no` and `getent hosts github.com` empty. Fix on that connection (without
  dropping the Wi-Fi): `nmcli con mod <network> ipv4.ignore-auto-dns yes ipv4.dns "1.1.1.1 8.8.8.8" && nmcli dev reapply wlan0`.
  Applied to the `casa` connection.
- **Watch out for 5 GHz networks:** the Pi 3B does not see them. On the iPhone hotspot: enable "Maximise
  compatibility".
- **If nothing works:** with the Pi out of the robot, Ethernet cable to the laptop with "Shared to other computers" (in
  NetworkManager: `ipv4.method shared`). The Pi gets an IP over DHCP (`nmap -sn 10.42.0.0/24`).

## How it was set up (to repeat it on another Pi)

[`setup_red_pi.sh`](setup_red_pi.sh), as root on the Pi, with `secrets.env`, `eduroam-ca.pem` and
`calleja-netwatch.sh` in the same folder:

1. `./setup_red_pi.sh check`: current state.
2. `./setup_red_pi.sh install`:
   - installs `network-manager`, `avahi-daemon`, `iw` and Tailscale;
   - creates the Wi-Fi profiles and the watchdog;
   - configures SSH;
   - renames the host to `calleja`;
   - stops cloud-init from setting `rpi3` again at boot.
3. `systemd-run --unit calleja-switch ./setup_red_pi.sh switch`: moves netplan from `systemd-networkd` to
   NetworkManager. It drops the wired SSH session: you have to find the IP again. `./setup_red_pi.sh rollback` undoes
   it.
4. `tailscale up --hostname=calleja --accept-dns=false`, open the URL it prints and approve the device.

The first time, the Pi had internet through the cable shared from the laptop. This procedure replaces the previous
single-Wi-Fi guide with netplan: now netplan only says "use NetworkManager" (`/etc/netplan/01-network-manager-all.yaml`).
The original configuration is in `/root/netplan-backup`.

## Limitations and pending work

- **`Calleja-AP` rescue network:** NetworkManager's AP mode does not work with the Pi 3B's `brcmfmac` (without
  `pmf disable` it is not created; with it, the laptop disassociates immediately, reason 17, and the Pi logs
  `brcmf_vif_set_mgmt_ie: vndr ie set error : -52`). Since 2026-12-18 it is brought up with `hostapd` (see
  "Architecture"). While it is up the Pi does not look for other networks: to go back, `calleja ap off`.
- Not tested: eduroam in other buildings (client isolation may change, but Tailscale does not depend on it).
- ROS 2 between the laptop and the Pi (RViz, teleop): DDS discovery does not go through Tailscale (there is no
  multicast). If needed, set `ROS_STATIC_PEERS` or a discovery server. Launching over SSH does not need it.
